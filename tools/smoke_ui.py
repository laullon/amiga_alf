"""Capture actual UI bitplanes through FS-UAE 3.2.35's console debugger.

Uses ALF-UI-smoke.adf only. No desktop capture/input permissions required.
Exercises the UI's native input adapters; it does not inject physical host input.
"""
import argparse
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


def run():
    out = ROOT / 'build/screenshots'
    out.mkdir(parents=True, exist_ok=True)
    image = ROOT / 'build/ALF-UI-smoke.adf'
    if not image.is_file():
        raise ValueError('run python3 tools/build_ui.py --smoke first')
    command = [EMULATOR, str(ROOT / 'emulator/alf-ui.fs-uae'),
        f'--floppy_drive_0={image}', '--kickstart_file=internal',
        f'--base-dir={ROOT / "build/fs-uae-smoke"}', '--fullscreen=0',
        '--automatic_input_grab=0', '--initial_input_grab=0', '--joystick_port_1=none',
        '--console_debugger=1', '--uae_boot_rom_uae=full']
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

    try:
        for stage in ['menu', 'selected', 'launch', 'empty', 'mouse']:
            state = prompt()
            addresses = re.findall(r'A0\s+([0-9A-Fa-f]{8})', state)
            if not addresses:
                raise RuntimeError('debugger did not report bitmap pointer in A0')
            bitmap = out / f'{stage}-bitmap.bin'
            send(f'S {bitmap} {addresses[-1]} 28')
            prompt()
            metadata = bitmap.read_bytes()
            stride, rows = struct.unpack_from('>2H', metadata)
            depth = metadata[5]
            if (stride, rows, depth) != (40, 256, 4):
                raise ValueError(f'unexpected live bitmap: {stride}/{rows}/{depth}')
            planes = struct.unpack_from('>4I', metadata, 8)
            for i, address in enumerate(planes):
                target = out / f'{stage}-p{i}.bin'
                send(f'S {target} {address:x} {stride*rows:x}')
                prompt()
            decode(out / stage, out / f'alf-{stage}.png')
            print(f'Captured {stage}: live {stride*8}x{rows}, {depth} planes', flush=True)
            send('q' if stage == 'mouse' else 'g')
        process.wait(timeout=15)
        if process.returncode:
            raise RuntimeError(f'emulator exit {process.returncode}')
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
    try:
        run()
    except (OSError, ValueError, RuntimeError, TimeoutError) as error:
        raise SystemExit(f'ui-smoke: {error}')
