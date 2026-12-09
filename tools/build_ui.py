"""Build a self-booting UI ADF with the pinned, project-local Amiga compiler."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import struct
import subprocess

ROOT = Path(__file__).resolve().parents[1]
DEFAULT_TOOLCHAIN = ROOT / '.local/toolchain/m68k-amigaos-gcc-16.2'
SWAP_TARGET = 'ALFTGT.ADF'
SWAP_MARKER = b'A.L.F. Gotek swap target v1'
BOOT_TARGET = 'ALFBOOT.ADF'
BOOT_MARKER = b'A.L.F. Gotek boot target v1'
BOOT_MARKER_OFFSET = 21 * 512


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


def build(toolchain, smoke=False, gotek_test=False, gotek_swap=False, gotek_boot=False, gotek_launcher=False):
    out = ROOT / 'build'
    out.mkdir(exist_ok=True)
    compiler = toolchain / 'bin/m68k-amigaos-gcc'
    objcopy = toolchain / 'bin/m68k-amigaos-objcopy'
    common = [str(compiler), '-m68000', '-mcrt=nix13']
    if smoke:
        common.append('-DALF_UI_SMOKE')
    if gotek_test or gotek_swap or gotek_boot or gotek_launcher:
        name, target = 'gotek-test', 'ALF-GOTEK-TEST'
        sources = ['amiga/probe/direct_read.c', 'amiga/src/alf_mfm.c', 'amiga/src/alf_da.c']
        common.append('-DALF_GOTEK_TEST')
        if gotek_launcher:
            name, target = 'gotek-launcher', 'ALF-GOTEK-LAUNCHER'
            sources.extend(['amiga/ui/model.c', 'amiga/ui/main.c', 'amiga/ui/compact_font.c'])
            common.append('-DALF_GOTEK_LAUNCHER')
        else:
            sources.append('amiga/probe/main.c')
        if gotek_boot or gotek_launcher:
            if gotek_boot:
                name, target = 'gotek-boot', 'ALF-GOTEK-BOOT'
                common.append('-DALF_GOTEK_BOOT')
            sources.append('amiga/probe/reboot.S')
            target_name, marker, offset = BOOT_TARGET, BOOT_MARKER, BOOT_MARKER_OFFSET
        elif gotek_swap:
            name, target = 'gotek-swap', 'ALF-GOTEK-SWAP'
            target_name, marker, offset = SWAP_TARGET, SWAP_MARKER, 0
        if gotek_swap or gotek_boot or gotek_launcher:
            common.extend(['-DALF_GOTEK_SWAP', f'-DALF_SWAP_TARGET="{target_name}"',
                           f'-DALF_SWAP_MARKER="{marker.decode()}"', f'-DALF_SWAP_OFFSET={offset}'])
    else:
        name, target = 'ui', 'ALF-UI'
        sources = ['amiga/ui/model.c', 'amiga/ui/main.c', 'amiga/ui/compact_font.c']
    if smoke:
        name += '-smoke'
        target += '-smoke'
    executable = out / ('alf-' + name)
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
    if (gotek_test or gotek_swap or gotek_boot) and len(payload) > (22 - 1) * 512:
        raise ValueError('Gotek test must boot entirely from cylinder zero')
    image = disk_image((out / 'bootblock.bin').read_bytes(), payload)
    (out / (target + '.adf')).write_bytes(image)
    version = subprocess.run([str(compiler), '--version'], check=True, capture_output=True,
                             text=True).stdout.splitlines()[0]
    result = {'compiler': version, 'target': target, 'smoke_probe': smoke,
              'payload_bytes': len(payload), 'adf_bytes': len(image),
              'sha256': hashlib.sha256(image).hexdigest(), **validate_hunks(payload)}
    if gotek_boot:
        padded_length = (len(payload) + 511) // 512 * 512
        if 512 + padded_length > offset:
            raise ValueError('boot target marker would overwrite the executable')
        target_disk = bytearray(image)
        target_disk[offset:offset+512] = marker.ljust(512, b'\0')
        fixture = 'ALFBOOT-smoke.adf' if smoke else target_name
        (out / fixture).write_bytes(target_disk)
        result['fixture'] = {'filename': fixture, 'sha256': hashlib.sha256(target_disk).hexdigest()}
    elif gotek_swap and not smoke:
        target_disk = marker.ljust(len(image), b'\0')
        (out / target_name).write_bytes(target_disk)
        result['fixture'] = {'filename': target_name, 'sha256': hashlib.sha256(target_disk).hexdigest()}
    (out / (name + '-build.json')).write_text(json.dumps(result, indent=2) + '\n')
    print(json.dumps(result, indent=2))


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--toolchain', type=Path,
                        default=Path(os.environ.get('ALF_TOOLCHAIN', DEFAULT_TOOLCHAIN)))
    parser.add_argument('--smoke', action='store_true', help='emulator-only framebuffer probe')
    targets = parser.add_mutually_exclusive_group()
    targets.add_argument('--gotek-test', action='store_true', help='build the read-only DF0 diagnostic disk')
    targets.add_argument('--gotek-swap', action='store_true', help='build the named-image swap test and target ADF')
    targets.add_argument('--gotek-boot', action='store_true', help='build the switch-and-reboot test and bootable target')
    targets.add_argument('--gotek-launcher', action='store_true', help='build the graphical Gotek launcher test for ALFBOOT.ADF')
    args = parser.parse_args()
    try:
        build(args.toolchain.resolve(), args.smoke, args.gotek_test, args.gotek_swap, args.gotek_boot, args.gotek_launcher)
    except (OSError, ValueError, subprocess.CalledProcessError) as error:
        parser.exit(1, f'build-ui: {error}\n')
