"""Build a self-booting UI ADF with the pinned, project-local Amiga compiler."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import struct
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
DEFAULT_TOOLCHAIN = ROOT / '.local/toolchain/m68k-amigaos-gcc-16.2'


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


def disk_image(boot, payload):
    validate_hunks(payload)
    if len(boot) > 492 or len(boot) % 4:
        raise ValueError('boot code must fit sector zero after the header')
    padded = payload + bytes((-len(payload)) % 512)
    if len(padded) + 512 > 901120:
        raise ValueError('payload does not fit an 880 KiB ADF')
    header = struct.pack('>4s4I', b'DOS\0', 0, 880, 0x60060000, len(padded))
    image = bytearray((header + boot).ljust(512, b'\0') + padded)
    image.extend(bytes(901120 - len(image)))
    struct.pack_into('>I', image, 4, checksum(image[:1024]) ^ 0xffffffff)
    if checksum(image[:1024]) != 0xffffffff:
        raise ValueError('internal boot checksum failure')
    return bytes(image)


def pack_preview(data):
    # High bit marks a repeated byte. Low bits store packet length minus one.
    result = bytearray()
    position = 0
    while position < len(data):
        run = 1
        while run < 128 and position + run < len(data) and data[position + run] == data[position]:
            run += 1
        if run >= 3:
            result.extend((0x80 | (run - 1), data[position]))
            position += run
        else:
            start = position
            position += 1
            while position < len(data) and position - start < 128:
                if position + 2 < len(data) and data[position] == data[position + 1] == data[position + 2]:
                    break
                position += 1
            result.append(position - start - 1)
            result.extend(data[start:position])
    return bytes(result)


def preview_data(out):
    with tempfile.TemporaryDirectory() as temporary:
        host_rasterizer = Path(temporary) / 'preview_art'
        subprocess.run([os.environ.get('HOST_CC', 'cc'), '-std=c99', '-O2', '-Wall', '-Wextra', '-Werror',
                        '-I', 'amiga/ui', 'tools/preview_art.c', '-o', str(host_rasterizer)],
                       cwd=ROOT, check=True)
        raw = subprocess.check_output([str(host_rasterizer)])
    layout, _, raw = raw.partition(b'\n')
    image_size, image_count = map(int, layout.split())
    if image_size <= 0 or image_count <= 0 or len(raw) != image_size * image_count:
        raise ValueError('invalid native preview data size')
    chunks = [pack_preview(raw[start:start + image_size]) for start in range(0, len(raw), image_size)]
    offsets = [0]
    for chunk in chunks:
        offsets.append(offsets[-1] + len(chunk))
    if offsets[-1] > 65535:
        raise ValueError('preview data exceeds the 16-bit offset table')
    packed = b''.join(chunks)
    rows = (', '.join(f'0x{value:02x}' for value in packed[i:i + 16])
            for i in range(0, len(packed), 16))
    (out / 'preview_data.inc').write_text(
        '/* Generated by tools/build_ui.py. */\n'
        'static const UWORD alf_art_offsets[] = {' + ', '.join(map(str, offsets)) + '};\n'
        'static const UBYTE alf_art_data[] = {\n    ' + ',\n    '.join(rows) + '\n};\n')
    return len(packed)


def build(toolchain, smoke=False):
    out = ROOT / 'build'
    out.mkdir(exist_ok=True)
    art_bytes = preview_data(out)
    compiler = toolchain / 'bin/m68k-amigaos-gcc'
    objcopy = toolchain / 'bin/m68k-amigaos-objcopy'
    common = [str(compiler), '-m68000', '-mcrt=nix13']
    if smoke:
        common.append('-DALF_UI_SMOKE')
    subprocess.run(common + ['-Os', '-fomit-frame-pointer', '-fno-builtin', '-nostdlib',
        '-Wall', '-Wextra', '-Werror', '-I', 'amiga/ui', '-iquote', str(out), '-Wa,--register-prefix-optional',
        '-Wl,-s', '-o', 'build/alf-ui', 'amiga/ui/start.S', 'amiga/ui/model.c',
        'amiga/ui/main.c', 'amiga/ui/compact_font.c', '-lgcc'], cwd=ROOT, check=True)
    subprocess.run(common + ['-c',
        '-Wa,--register-prefix-optional,--bitwise-or,--base-size-default-16,--disp-size-default-16,--pcrel',
        'amiga/boot/bootblock.S', '-o', 'build/bootblock.o'], cwd=ROOT, check=True)
    subprocess.run([str(objcopy), '-O', 'binary', 'build/bootblock.o', 'build/bootblock.bin'],
                   cwd=ROOT, check=True)
    payload = (out / 'alf-ui').read_bytes()
    image = disk_image((out / 'bootblock.bin').read_bytes(), payload)
    target = out / ('ALF-UI-smoke.adf' if smoke else 'ALF-UI.adf')
    target.write_bytes(image)
    version = subprocess.run([str(compiler), '--version'], check=True, capture_output=True,
                             text=True).stdout.splitlines()[0]
    result = {'compiler': version, 'target': '68000 / no Workbench / UI simulation', 'smoke_probe': smoke,
              'payload_bytes': len(payload), 'adf_bytes': len(image), 'preview_asset_bytes': art_bytes,
              'sha256': hashlib.sha256(image).hexdigest(), **validate_hunks(payload)}
    (out / ('ui-smoke-build.json' if smoke else 'ui-build.json')).write_text(json.dumps(result, indent=2) + '\n')
    print(json.dumps(result, indent=2))


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--toolchain', type=Path,
                        default=Path(os.environ.get('ALF_TOOLCHAIN', DEFAULT_TOOLCHAIN)))
    parser.add_argument('--smoke', action='store_true', help='emulator-only framebuffer probe')
    args = parser.parse_args()
    try:
        build(args.toolchain.resolve(), args.smoke)
    except (OSError, ValueError, subprocess.CalledProcessError) as error:
        parser.exit(1, f'build-ui: {error}\n')
