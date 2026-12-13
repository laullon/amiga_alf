"""Build a self-booting UI ADF with the pinned, project-local Amiga compiler."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import stat
import struct
import subprocess
import zlib
from library_names import SHORT_ADF, valid_disk_name, boot_key

ROOT = Path(__file__).resolve().parents[1]
DEFAULT_TOOLCHAIN = ROOT / '.local/toolchain/m68k-amigaos-gcc-16.2'
LAUNCHER_IDENTITY = b'A.L.F. LAUNCHER IMAGE V1'
LAUNCHER_IDENTITY_OFFSET = 512 - len(LAUNCHER_IDENTITY)
USB_CATALOG_GAMES = 4096
USB_CATALOG_BYTES = 512 * 1024
ADF_SECTOR_BYTES = 512
ADF_CYLINDER_SECTORS = 22
ADF_CYLINDER_BYTES = ADF_SECTOR_BYTES * ADF_CYLINDER_SECTORS
ADF_SECTORS = 1760
# Two descriptor tracks precede two cache banks; see alf_catalog_cache.h.
CACHE_DESCRIPTOR0 = 6 * ADF_CYLINDER_BYTES

# FlashFloppy v3.44 src/image/image.c, TARGET_shugart.
FLASHFLOPPY_IMAGES = frozenset(
    'adf atr d1m d2m d4m d81 dsk hdm hfe img ima out sf7 st adl adm mbd mgt fdi '
    'trd opd ssd dsd sdu jvc vdk v9t9 xdf'.split()
)


def validate_hunks(data):
    """Accept only the bounded HUNK subset understood by our boot loader."""
    position = 0

    def word():
        nonlocal position
        if position + 4 > len(data):
            raise ValueError('truncated executable')
        result = struct.unpack_from('>I', data, position)[0]
        position += 4
        return result

    if word() != 0x3f3 or word() != 0:
        raise ValueError('expected HUNK_HEADER without resident names')
    count, first, last = word(), word(), word()
    if not 1 <= count <= 32 or first != 0 or last != count - 1:
        raise ValueError('unsupported hunk table')
    sizes = [word() for _ in range(count)]
    for size in sizes:
        if (size & 0x3fffffff) == 0 or (size & 0x3fffffff) > 65535:
            raise ValueError('hunk exceeds loader size limits')
        if (size & 0xc0000000) == 0xc0000000:
            raise ValueError('extended memory flags unsupported')
    memory = 0
    for hunk, allocation in enumerate(sizes):
        kind, length = word(), word()
        if kind not in (0x3e9, 0x3ea, 0x3eb) or (hunk == 0 and kind != 0x3e9):
            raise ValueError('unsupported hunk kind or entry hunk')
        if not 1 <= length <= 65535 or length > (allocation & 0x3fffffff):
            raise ValueError('invalid hunk length')
        memory += (allocation & 0x3fffffff) * 4
        if kind != 0x3eb:
            position += length * 4
            if position > len(data):
                raise ValueError('truncated hunk data')
        tag = word()
        if tag == 0x3ec:
            while True:
                relocations = word()
                if not relocations:
                    break
                if relocations > 65535 or word() >= count:
                    raise ValueError('invalid relocation group')
                for _ in range(relocations):
                    offset = word()
                    if offset & 1 or offset + 4 > length * 4:
                        raise ValueError('relocation outside hunk or unaligned')
            tag = word()
        if tag != 0x3f2:
            raise ValueError('unsupported executable subhunk')
    if position != len(data):
        raise ValueError('unexpected executable trailer')
    return {'hunks': count, 'allocated_hunk_bytes': memory}


def checksum(data):
    if len(data) % 4:
        raise ValueError('checksum input must be longword-aligned')
    total = 0
    for (value,) in struct.iter_unpack('>I', data):
        total += value
        if total > 0xffffffff:
            total -= 0xffffffff
    return total


def disk_image(boot, payload, reserve_cache=True):
    """Pack the native loader and HUNK payload into a raw bootable DD ADF.

    Sector zero holds the header, code and launcher identity marker. Payload
    starts at sector one; the Amiga boot checksum covers both first sectors.
    Official/cache images reserve descriptor tracks; read-only emulator fixtures
    can use the full image and cannot pass the cache writer identity/layout gate.
    """
    validate_hunks(payload)
    if len(boot) > LAUNCHER_IDENTITY_OFFSET - 20 or len(boot) % 4:
        raise ValueError('boot code must fit sector zero after the header')
    padded = payload + bytes((-len(payload)) % 512)
    if len(padded) + 512 > 901120:
        raise ValueError('payload does not fit an 880 KiB ADF')
    if reserve_cache and len(padded) + 512 > CACHE_DESCRIPTOR0:
        raise ValueError('payload overlaps the reserved cache descriptor tracks')
    header = struct.pack('>4s4I', b'DOS\0', 0, 880, 0x60060000, len(padded))
    image = bytearray((header + boot).ljust(512, b'\0') + padded)
    image.extend(bytes(901120 - len(image)))
    image[LAUNCHER_IDENTITY_OFFSET:512] = LAUNCHER_IDENTITY
    struct.pack_into('>I', image, 4, checksum(image[:1024]) ^ 0xffffffff)
    if checksum(image[:1024]) != 0xffffffff:
        raise ValueError('internal boot checksum failure')
    return bytes(image)


def selectable_entries(directory):
    """Model v3.44 native navigation for the Amiga/OLED test setup.

    Extra selectable files or folders can take slot one on directory entry.
    Dotfiles and hidden entries are skipped as they are by FlashFloppy.
    """
    entries = set()
    for path in directory.iterdir():
        if path.name.startswith('.'):
            continue
        info = path.stat()
        if (getattr(info, 'st_flags', 0) & getattr(stat, 'UF_HIDDEN', 0)
                or getattr(info, 'st_file_attributes', 0) & getattr(stat, 'FILE_ATTRIBUTE_HIDDEN', 0)):
            continue
        if stat.S_ISDIR(info.st_mode):
            if path.name != '__MACOSX':
                entries.add(path.name)
        elif stat.S_ISREG(info.st_mode):
            extension = path.suffix[1:].lower()
            if extension in FLASHFLOPPY_IMAGES and (extension != 'adf' or info.st_size % ADF_CYLINDER_BYTES == 0):
                entries.add(path.name)
    return entries


def disk_sample(path, alternatives, fingerprints=None):
    """Choose one sector outside cylinder zero that distinguishes this disk.

    Shared boot cylinders are common in full libraries. Cache compact CRC
    arrays rather than repeatedly reading every alternative for every title.
    Normal independent disks usually need just the first 16 KiB window.
    """
    if alternatives:
        from array import array
        fingerprints = fingerprints if fingerprints is not None else {}
        for image in [path, *alternatives]:
            if image in fingerprints: continue
            values = array('I')
            with image.open('rb') as disk:
                disk.seek(ADF_CYLINDER_BYTES)
                for sector in range(ADF_CYLINDER_SECTORS, ADF_SECTORS):
                    block = disk.read(ADF_SECTOR_BYTES)
                    if len(block) != ADF_SECTOR_BYTES:
                        raise ValueError(f'game image is truncated: {image}')
                    values.append(zlib.crc32(block))
            fingerprints[image] = values
        others = [fingerprints[image] for image in alternatives]
        for index, crc in enumerate(fingerprints[path]):
            if all(crc != other[index] for other in others):
                return ADF_CYLINDER_SECTORS + index, crc
        raise ValueError(f'boot disk is indistinguishable from another selectable disk: {path}')
    with path.open('rb') as disk:
        disk.seek(ADF_CYLINDER_BYTES)
        for start in range(ADF_CYLINDER_SECTORS, ADF_SECTORS, 32):
            count = min(32, ADF_SECTORS - start)
            window = disk.read(count * ADF_SECTOR_BYTES)
            if len(window) != count * ADF_SECTOR_BYTES:
                raise ValueError(f'game image is truncated: {path}')
            for index in range(count):
                block = window[index * ADF_SECTOR_BYTES:(index + 1) * ADF_SECTOR_BYTES]
                if any(block): return start + index, zlib.crc32(block)
    raise ValueError(f'ADF has no verifiable data after cylinder zero: {path}')


def read_game_catalog(path, maximum):
    """Validate the manifest and on-disk layout before emitting launch records.

    Only disk one must boot. All declared disks participate in verification;
    game folders must contain exactly the selectable disks in the manifest.
    """
    catalog = json.loads(path.read_text())
    if not isinstance(catalog, dict) or not isinstance(catalog.get('games'), list):
        raise ValueError('game catalog must contain a games list')
    games = catalog['games']
    if not 1 <= len(games) <= maximum:
        raise ValueError(f'game catalog must have 1 to {maximum} games')
    directory = catalog.get('directory', '.')
    if not isinstance(directory, str):
        raise ValueError('game directory must be a path')
    directory = path.parent / directory

    records, selections, checksums = [], set(), {}
    for entry in games:
        if not isinstance(entry, dict):
            raise ValueError('game entry must contain title and image')
        title = entry.get('title')
        if not isinstance(title, str) or not re.fullmatch(r'[ -~]{1,23}', title) or not title.strip():
            raise ValueError('game title must have 1 to 23 printable ASCII characters')
        folder = entry.get('folder')
        if folder is not None and (not isinstance(folder, str) or not re.fullmatch(r'[A-Z0-9_]{1,8}', folder)):
            raise ValueError('game folder must be a short uppercase name')
        disk_directory = directory / folder if folder else directory
        if 'image' in entry and 'disks' in entry:
            raise ValueError('use image for one disk or disks for an ordered set')
        images = entry.get('disks', [entry.get('image')])
        if not isinstance(images, list) or not 1 <= len(images) <= 99:
            raise ValueError('disks must be a non-empty list of up to 99 ADFs')
        disk_names = set()
        for filename in images:
            if not valid_disk_name(filename) or (not folder and not SHORT_ADF.fullmatch(filename)):
                raise ValueError('game image needs a valid FAT ADF name; root launches require uppercase 8.3')
            if filename.casefold() in {n.casefold() for n in disk_names} or filename.upper() in ('ALFGAMES.ADF', 'ALFBOOT.ADF'):
                raise ValueError(f'duplicate or reserved image name: {filename}')
            image = disk_directory / filename
            if image.stat().st_size != ADF_SECTORS * ADF_SECTOR_BYTES:
                raise ValueError(f'game image is not an 880 KiB ADF: {filename}')
            disk_names.add(filename)
            if image not in checksums:
                with image.open('rb') as disk:
                    cylinder = disk.read(ADF_CYLINDER_BYTES)
                if len(cylinder) != ADF_CYLINDER_BYTES:
                    raise ValueError(f'game image is truncated: {filename}')
                crc = zlib.crc32(cylinder)
                checksums[image] = crc

        # Serialize a compact stable identity for folder launches, but keep
        # using the actual first filename for every host read/fingerprint.
        name = boot_key(entry, images)
        selection = folder or name
        if selection in selections:
            raise ValueError(f'duplicate launch target: {selection}')
        if folder:
            if images != sorted(images, key=str.casefold):
                raise ValueError(f'disks must be in filename order in the game folder: {folder}')
            visible = selectable_entries(disk_directory)
            if visible != disk_names:
                differences = ', '.join(sorted(visible ^ disk_names))
                raise ValueError(f'selectable entries differ from the disk list in {folder}: {differences}')
        image = disk_directory / images[0]
        with image.open('rb') as disk:
            boot = disk.read(1024)
        if len(boot) != 1024 or checksum(boot) != 0xffffffff:
            raise ValueError(f'game image has an invalid boot block: {name}')
        selections.add(selection)
        records.append((title, folder, name, len(images), image, [disk_directory / item for item in images]))

    result = []
    boot_groups = {}
    for record in records:
        boot_groups.setdefault(checksums[record[4]], []).append(record[4])
    fingerprints, content_hashes = {}, {}

    def content_digest(image):
        if image not in content_hashes:
            digest = hashlib.sha256()
            with image.open('rb') as disk:
                for block in iter(lambda: disk.read(1024 * 1024), b''): digest.update(block)
            content_hashes[image] = digest.digest()
        return content_hashes[image]

    for title, folder, name, count, image, game_disks in records:
        crc = checksums[image]
        # Equal first disks in different releases (e.g. Falcon publishers)
        # are the same expected medium. Byte-identical external boots need
        # no disambiguation; both mandatory runtime CRC reads still apply.
        alternatives = [other for other in boot_groups[crc] if other != image
                        and content_digest(other) != content_digest(image)]
        # Within a declared set, identical disk-one/data-disk content is an
        # ambiguity: keep it in the checks so the manifest is rejected.
        alternatives.extend(other for other in game_disks if other != image
                            and checksums[other] == crc and other not in alternatives)
        sector, sample_crc = disk_sample(image, alternatives, fingerprints)
        result.append((title, folder, name, count, crc, sector, sample_crc))
    return result


def build(toolchain, emulator=False, smoke=False, probe=False,
          catalog_name='ALFCAT.BIN', catalog_fixture=None, splash_preview=False, adf_cache_benchmark=False, adf_cache_games=4096, adf_cache_mode="lz4", adf_cache_catalog=None):
    """Build the official launcher, or the same UI with emulator-only fixtures.

    Hardware always reads USB metadata and uses the verified game launch path.
    Emulator builds replace only the catalog/input fixture and optional launch
    backend; no sample game records or debugger traps enter the official ADF.
    """
    if (smoke or probe or catalog_fixture or splash_preview) and not emulator:
        raise ValueError('--smoke, --probe and --catalog-fixture require --emulator')
    if adf_cache_benchmark and (not emulator or not smoke or probe or splash_preview or catalog_fixture):
        raise ValueError('--adf-cache-benchmark requires --emulator --smoke without other fixtures/probes')
    if not re.fullmatch(r'[A-Z0-9_]{1,8}\.BIN', catalog_name):
        raise ValueError('catalog name must be an uppercase 8.3 BIN name')
    if adf_cache_mode not in ('raw','lz4'):
        raise ValueError('invalid cache benchmark encoding')
    if not 1 <= adf_cache_games <= 4096:
        raise ValueError('cache benchmark count must be 1 to 4096')
    if not adf_cache_benchmark and (adf_cache_games != 4096 or adf_cache_mode != 'lz4' or adf_cache_catalog):
        raise ValueError('cache fixture options require --adf-cache-benchmark')
    cache_fixture_records = cache_fixture_id = None
    if adf_cache_benchmark:
        from adf_cache_fixture import prepared_records, source_id
        if adf_cache_catalog:
            from packed_catalog import unpack_catalog
            from prepare_adf import records_from_text
            raw = unpack_catalog(adf_cache_catalog.read_bytes())
            cache_fixture_records = records_from_text(raw)
            adf_cache_games = len(cache_fixture_records)//74
            cache_fixture_id = hashlib.sha256(raw).digest()
        else:
            cache_fixture_records = prepared_records(adf_cache_games)
            cache_fixture_id = source_id(adf_cache_games)
    out = ROOT / 'build'
    out.mkdir(exist_ok=True)
    from afterglow import generate as assemble_scenery
    assemble_scenery(out / 'alf_scenery.inc')
    compiler = toolchain / 'bin/m68k-amigaos-gcc'
    objcopy = toolchain / 'bin/m68k-amigaos-objcopy'
    target = 'ALF'
    common = [str(compiler), '-iquote', str(out), '-m68000', '-mcrt=nix13', '-DALF_CATALOG_68000', '-DALF_LZ4_68000', '-DALF_PROFILE_ENABLED',
              f'-DALF_CATALOG_NAME="{catalog_name}"',
              f'-DALF_CATALOG_FAT_NAME="{catalog_name.split(".")[0].ljust(8)}BIN"']
    sources = ['amiga/ui/keyboard.c', 'amiga/ui/keyboard_handler.S', 'amiga/ui/favourites_worker.c', 'amiga/ui/model.c', 'amiga/ui/main.c', 'amiga/ui/compact_font.c', 'amiga/ui/splash.c',
               'amiga/src/alf_catalog.c', 'amiga/src/alf_profile.c', 'amiga/asm/catalog_68000.S', 'amiga/asm/lz4_68000.S',
               'amiga/src/alf_lz4.c', 'amiga/src/alf_packed.c', 'amiga/src/alf_adf.c',
               'amiga/src/alf_cache_checks.c', 'amiga/src/alf_catalog_cache.c', 'amiga/src/alf_cache_lz4.c',
               'amiga/src/alf_preferences.c', 'amiga/flashfloppy/cache_disk.c']
    if emulator:
        target += '-emulator'
        common.append('-DALF_EMULATOR')
        if adf_cache_benchmark:
            common.extend(['-DALF_ADF_CACHE_BENCHMARK', f'-DALF_ADF_CACHE_GAMES={adf_cache_games}'])
            sources.extend(['amiga/tests/adf_cache_benchmark.c', 'amiga/tests/cache_checks_vectors.c'])
            (out / 'alf_adf_cache_id.inc').write_text(','.join(str(b) for b in cache_fixture_id)+'\n')
        else:
            fixture = (catalog_fixture or ROOT / 'emulator/catalog.txt').read_text(encoding='ascii')
            if len(fixture) > USB_CATALOG_BYTES:
                raise ValueError('emulator catalog exceeds the runtime buffer')
            # Keep a large fixture in its own DATA hunk. Read-only constants join
            # CODE on this toolchain, which can exceed the boot loader's per-hunk
            # bound when the native MFM test corpus and full library coexist.
            from packed_catalog import pack_catalog
            common.append(f'-DALF_PREVIEW_GAMES={len(fixture.splitlines())-1}')
            packed = pack_catalog(fixture.encode('ascii'))
            (out / 'alf_catalog_emulator.inc').write_text(
                'static uint8_t fixture[] = {' + ','.join(str(byte) for byte in packed) + '};\n')
    if not emulator or probe or adf_cache_benchmark:
        sources.extend(['amiga/flashfloppy/transport.c', 'amiga/flashfloppy/reboot.S',
                        'amiga/src/alf_mfm.c', 'amiga/src/alf_da.c',
                        'amiga/src/alf_fat32.c', 'amiga/asm/mfm_68000.S',
                        'amiga/flashfloppy/catalog_cache.c'])
        common.extend(['-DALF_MFM_68000', '-DALF_PROFILE_ENABLED'])
    if probe:
        common.append('-DALF_EMULATOR_PROBE')
        target += '-probe'
    if splash_preview:
        if smoke:
            raise ValueError('--splash-preview cannot be combined with --smoke')
        common.append('-DALF_SPLASH_PREVIEW')
        target += '-preview'
    if smoke and probe:
        from generate_mfm_fixture import generate
        generate(out / 'alf_mfm_fixture.inc')
        from generate_lz4_fixture import generate as generate_lz4
        generate_lz4(out / 'alf_lz4_fixture.inc')
        sources.extend(['amiga/tests/mfm_emulator.c', 'amiga/tests/mfm_reference.c',
                        'amiga/tests/mfm_abi.S', 'amiga/tests/catalog_reference.c',
                        'amiga/tests/catalog_emulator.c', 'amiga/tests/lz4_reference.c',
                        'amiga/tests/lz4_emulator.c'])
    if smoke:
        common.append('-DALF_UI_SMOKE')
        target += '-smoke'
    if adf_cache_benchmark:
        target += '-adf-cache'
    executable = out / (target + '.hunk')
    subprocess.run(common + ['-Os', '-fomit-frame-pointer', '-fno-builtin', '-nostdlib',
        '-Wall', '-Wextra', '-Werror', '-I', 'amiga/include', '-I', 'amiga/ui',
        '-Wa,--register-prefix-optional', '-Wl,-s', '-o', str(executable), 'amiga/ui/start.S',
        *sources, '-lgcc'], cwd=ROOT, check=True)
    subprocess.run(common + ['-c',
        '-Wa,--register-prefix-optional,--bitwise-or,--base-size-default-16,--disp-size-default-16,--pcrel',
        'amiga/boot/bootblock.S', '-o', 'build/bootblock.o'], cwd=ROOT, check=True)
    subprocess.run([str(objcopy), '-O', 'binary', 'build/bootblock.o', 'build/bootblock.bin'],
                   cwd=ROOT, check=True)
    payload = executable.read_bytes()
    image = disk_image((out / 'bootblock.bin').read_bytes(), payload,
                       reserve_cache=not emulator or adf_cache_benchmark)
    if adf_cache_benchmark:
        from adf_cache_fixture import seed_benchmark
        image = seed_benchmark(image, adf_cache_games, adf_cache_mode == 'lz4', cache_fixture_records, cache_fixture_id)
    (out / (target + '.adf')).write_bytes(image)
    version = subprocess.run([str(compiler), '--version'], check=True, capture_output=True,
                             text=True).stdout.splitlines()[0]
    result = {'compiler': version, 'target': target, 'emulator': emulator, 'smoke': smoke,
              'catalog_name': catalog_name, 'adf_cache_benchmark': adf_cache_benchmark, 'payload_bytes': len(payload), 'adf_bytes': len(image),
              'sha256': hashlib.sha256(image).hexdigest(), **validate_hunks(payload)}
    if adf_cache_benchmark:
        from adf_cache_format import decode_descriptor, DESCRIPTOR0
        d = decode_descriptor(image[DESCRIPTOR0:DESCRIPTOR0+512], 0)
        result['cache_fixture'] = {'games': adf_cache_games, 'codec': d['codec'], 'stored_bytes': d['stored'], 'record_bytes': len(cache_fixture_records)}
    (out / (target + '-build.json')).write_text(json.dumps(result, indent=2) + '\n')
    print(json.dumps(result, indent=2))


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--toolchain', type=Path,
                        default=Path(os.environ.get('ALF_TOOLCHAIN', DEFAULT_TOOLCHAIN)))
    parser.add_argument('--emulator', action='store_true', help='use local catalog fixture and simulated launch')
    parser.add_argument('--splash-preview', action='store_true', help='emulator splash holds until Enter/click')
    parser.add_argument('--smoke', action='store_true', help='emulator-only scripted framebuffer checks')
    parser.add_argument('--probe', action='store_true', help='exercise real no-DA launch failure in emulator')
    parser.add_argument('--catalog-name', default='ALFCAT.BIN', help='USB root catalog filename')
    parser.add_argument('--catalog-fixture', type=Path, help='emulator-only catalog text fixture')
    parser.add_argument('--adf-cache-benchmark', action='store_true',
                        help='emulator smoke only: read 4096 prepared records from ADF sectors')
    parser.add_argument('--adf-cache-games', type=int, default=4096, help='benchmark fixture size; use 8 for routine tests')
    parser.add_argument('--adf-cache-mode', choices=['raw','lz4'], default='lz4')
    parser.add_argument('--adf-cache-catalog', type=Path, help='benchmark this verified full catalog instead of synthetic records')
    args = parser.parse_args()
    try:
        build(args.toolchain.resolve(), args.emulator, args.smoke, args.probe,
              args.catalog_name, args.catalog_fixture, args.splash_preview, args.adf_cache_benchmark, args.adf_cache_games, args.adf_cache_mode, args.adf_cache_catalog)
    except (OSError, ValueError, subprocess.CalledProcessError) as error:
        parser.exit(1, f'build-ui: {error}\n')
