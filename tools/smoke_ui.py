"""Capture actual UI bitplanes through FS-UAE 3.2.35's console debugger.

Uses emulator-only ADF builds. No desktop capture/input permissions required.
Exercises the UI's native input adapters; it does not inject physical host input.
"""
import argparse
import json
import os
from pathlib import Path
import re
import select
import struct
import subprocess
import time
from decode_ui_capture import decode

ROOT = Path(__file__).resolve().parents[1]
EMULATOR = '/Applications/FS-UAE.app/Contents/MacOS/fs-uae'


def verify_frame_changes(out):
    def changed_pixels(before, after):
        plane_pairs = [((out / f'{before}-p{i}.bin').read_bytes(),
                        (out / f'{after}-p{i}.bin').read_bytes()) for i in range(3)]
        for offset in range(10240):
            changed = 0
            for left, right in plane_pairs:
                changed |= left[offset] ^ right[offset]
            for bit in range(8):
                if changed & (0x80 >> bit):
                    yield ((offset % 40) * 8 + bit, offset // 40)

    cases = [
        ('menu', 'selected', [(8, 86, 304, 106), (8, 108, 304, 128)]),
        ('selected', 'dismiss', []),
        ('dismiss', 'favourite', [(8, 108, 304, 128)]),
    ]
    for before, after, bounds in cases:
        changed_regions = set()
        for x, y in changed_pixels(before, after):
            for index, (left, top, right, bottom) in enumerate(bounds):
                if left <= x < right and top <= y < bottom:
                    changed_regions.add(index)
                    break
            else:
                raise RuntimeError(f'{before} → {after}: unexpected pixel change at {x},{y}')
        if len(changed_regions) != len(bounds):
            raise RuntimeError(f'{before} → {after}: expected changes in all affected regions')
    print('Verified selection, dialog restoration and favourite frame differences', flush=True)


def run(kickstart, out=None, probe='', boot_target=False, fast_seek=False):
    if fast_seek and probe != 'catalog-speed':
        raise ValueError('--fast-seek requires --catalog-speed')
    mode = ('boot-target-' if boot_target else probe + '-' if probe else '') + kickstart.stem
    if fast_seek:
        mode += '-fast'
    out = (out or ROOT / 'build' / f'screenshots-{mode}').resolve()
    if any(char.isspace() for char in str(out)):
        raise ValueError('the emulator debugger requires an output path without spaces')
    out.mkdir(parents=True, exist_ok=True)
    image_name = 'ALFBOOT-smoke.adf' if boot_target else f'ALF-{probe.upper() or "UI"}-smoke.adf'
    if probe in ('usb-catalog', 'catalog-speed'):
        image_name = 'ALFFAST-smoke.adf' if fast_seek else 'ALFRUN-smoke.adf'
    if probe == 'gotek-games':
        image_name = 'ALFGAMES-smoke.adf'
    image = ROOT / 'build' / image_name
    if not image.is_file():
        option = ' --gotek-boot' if boot_target else f' --{probe}' if probe else ''
        if probe == 'catalog-speed':
            option = ' --usb-catalog --catalog-fixture <catalog.txt>'
            if fast_seek:
                option += ' --fast-seek'
        if probe == 'gotek-games':
            option = ' --game-catalog <catalog.json>'
        raise ValueError(f'run python3 tools/build_ui.py --smoke{option} first')
    if not kickstart.is_file():
        raise ValueError('Kickstart file does not exist')
    rom = str(kickstart.resolve())
    command = [EMULATOR, str(ROOT / 'emulator/alf-ui.fs-uae'),
        f'--floppy_drive_0={image}', f'--kickstart_file={rom}',
        f'--base-dir={ROOT / f"build/fs-uae-smoke-{mode}"}', '--fullscreen=0',
        '--automatic_input_grab=0', '--initial_input_grab=0', '--joystick_port_1=none',
        '--console_debugger=1', '--uae_boot_rom_uae=full', '--ntsc_mode=0']
    process = subprocess.Popen(command, cwd=ROOT, stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                               stderr=subprocess.STDOUT)
    pending = b''
    transcript = bytearray()

    def prompt():
        nonlocal pending
        deadline = time.monotonic() + 40
        while time.monotonic() < deadline:
            if pending.endswith(b'>'):
                result = pending.decode(errors='replace')
                pending = b''
                return result
            ready, _, _ = select.select([process.stdout], [], [], 1)
            if ready:
                block = os.read(process.stdout.fileno(), 8192)
                if not block:
                    raise RuntimeError(f'emulator exited before debugger prompt ({process.poll()})')
                pending += block
                transcript.extend(block)
        raise TimeoutError('no debugger prompt within 40 seconds')

    def send(command):
        process.stdin.write((command + '\n').encode())
        process.stdin.flush()

    stages = ['ready', 'result'] if probe else [
        'menu', 'selected', 'launch', 'dismiss', 'favourite', 'empty', 'mouse', 'scroll']
    if probe in ('gotek-launcher', 'gotek-games', 'usb-catalog'):
        stages = ['menu', 'result', 'dismiss']
    if probe == 'catalog-speed':
        stages = ['probe', 'menu', 'selected', 'scroll', 'middle', 'last', 'launch', 'result', 'dismiss']
    if boot_target:
        stages = ['before-reboot', 'after-reboot']
    scanlines = {}
    try:
        for stage in stages:
            state = prompt()
            addresses = re.findall(r'A0\s+([0-9A-Fa-f]{8})', state)
            elapsed = re.findall(r'A1\s+([0-9A-Fa-f]{8})', state)
            if not addresses or not elapsed:
                raise RuntimeError('debugger did not report bitmap pointer and timing')
            scanlines[stage] = int(elapsed[-1], 16)
            if scanlines[stage] == 0xffffffff:
                raise RuntimeError(f'{stage}: VBlank signal did not reach the launcher task')
            bitmap = out / f'{stage}-bitmap.bin'
            send(f'S {bitmap} {addresses[-1]} 28')
            prompt()
            metadata = bitmap.read_bytes()
            stride, rows = struct.unpack_from('>2H', metadata)
            depth = metadata[5]
            if (stride, rows, depth) != (40, 256, 3):
                raise ValueError(f'unexpected live bitmap: {stride}/{rows}/{depth}')
            planes = struct.unpack_from('>3I', metadata, 8)
            for i, address in enumerate(planes):
                target = out / f'{stage}-p{i}.bin'
                send(f'S {target} {address:x} {stride*rows:x}')
                prompt()
            decode(out / stage, out / f'alf-{stage}.png')
            print(f'Captured {stage}: live {stride*8}x{rows}, {depth} planes', flush=True)
            send('q' if stage == stages[-1] else 'g')
        process.wait(timeout=15)
        if process.returncode:
            raise RuntimeError(f'emulator exit {process.returncode}')
        if boot_target:
            if list(scanlines.values()) != [0xb007, 0xb007]:
                raise RuntimeError(f'boot target checkpoint failed: {scanlines}')
            (out / 'result.json').write_text(json.dumps({'reboot_passed': True}) + '\n')
            print('Booted the same target ADF twice with an actual guest reboot', flush=True)
            return
        if probe:
            # FS-UAE has an ordinary floppy image. Both raw-read timeout and
            # a completed read without a DA status are expected negative cases.
            outcome = scanlines.pop('result')
            result = outcome & 255
            remount = (outcome >> 8) & 255
            if outcome >> 16:
                raise RuntimeError('diagnostic tried to switch images without a DA reply')
            if result not in (6, 7):
                raise RuntimeError(f'unexpected diagnostic result {result}')
            if remount != 1:
                raise RuntimeError(f'fresh boot-block reread failed ({remount})')
            if 'dismiss' in stages:
                before = 'last' if probe == 'catalog-speed' else 'menu'
                for plane in range(3):
                    if (out / f'{before}-p{plane}.bin').read_bytes() != (out / f'dismiss-p{plane}.bin').read_bytes():
                        raise RuntimeError('dismissing the launch error did not restore the graphics')
                print('Launcher stayed in the UI and restored the menu after dismissal', flush=True)
            (out / 'result.json').write_text(json.dumps({'probe_result': result, 'remount_passed': True}) + '\n')
            print(f'Gotek diagnostic reported no reply ({result}) and reread the same boot block', flush=True)
            if probe != 'catalog-speed':
                return
        if probe == 'catalog-speed':
            if (out / 'alf-menu.png').read_bytes() == (out / 'alf-last.png').read_bytes():
                raise RuntimeError('catalog did not scroll to the final entry')
        else:
            verify_frame_changes(out)
        measurements = {stage: round(count * 0.064, 3) for stage, count in scanlines.items()}
        (out / 'timing.json').write_text(json.dumps({'scanlines': scanlines, 'pal_ms': measurements}, indent=2) + '\n')
        if probe == 'catalog-speed':
            print(f"Emulated catalog probe on an ordinary ADF: {measurements['probe'] / 1000:.2f} s", flush=True)
            print(f"Emulated launch probe on an ordinary ADF: {measurements['launch'] / 1000:.2f} s", flush=True)
        print(f"Emulated PAL selection redraw: {measurements['selected']:.2f} ms", flush=True)
    finally:
        if process.poll() is None:
            process.terminate()
            try:
                process.wait(timeout=10)
            except subprocess.TimeoutExpired:
                process.kill()
                process.wait()
        (out / 'smoke-transcript.txt').write_bytes(transcript)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--kickstart', type=Path, default=ROOT / '.local/roms/kick34005.A500',
                        help='path to the local Kickstart ROM')
    parser.add_argument('--output', type=Path, help='directory for captures and timing')
    targets = parser.add_mutually_exclusive_group()
    targets.add_argument('--gotek-test', dest='probe', action='store_const', const='gotek-test', help='exercise the diagnostic on an ordinary emulated floppy')
    targets.add_argument('--gotek-swap', dest='probe', action='store_const', const='gotek-swap', help='verify that swap is skipped without DA')
    targets.add_argument('--gotek-boot', dest='probe', action='store_const', const='gotek-boot', help='verify no reboot is attempted without a mount')
    targets.add_argument('--gotek-launcher', dest='probe', action='store_const', const='gotek-launcher', help='exercise launch and error dismissal from the graphical menu')
    targets.add_argument('--gotek-games', dest='probe', action='store_const', const='gotek-games', help='exercise the selected game launch and failure handling')
    targets.add_argument('--usb-catalog', dest='probe', action='store_const', const='usb-catalog', help='exercise runtime catalog parsing and launch in FS-UAE')
    targets.add_argument('--catalog-speed', dest='probe', action='store_const', const='catalog-speed', help='time catalog loading, navigation, and the launch probe')
    targets.add_argument('--boot-target', action='store_true', help='verify a software reset boots the target ADF again')
    parser.add_argument('--fast-seek', action='store_true', help='use the fast-seek edition of the timing ADF')
    args = parser.parse_args()
    try:
        run(args.kickstart, args.output, args.probe or '', args.boot_target, args.fast_seek)
    except (OSError, ValueError, RuntimeError, TimeoutError) as error:
        raise SystemExit(f'ui-smoke: {error}')
