"""Run the native emulator UI build in local FS-UAE."""
import argparse
import os
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--kickstart', type=Path, default=ROOT / '.local/roms/kick34005.A500',
                    help='path to the local Kickstart ROM')
parser.add_argument('--splash-preview', action='store_true', help='run the held splash preview')
args = parser.parse_args()
image = ROOT / 'build' / ('ALF-emulator-preview.adf' if args.splash_preview else 'ALF-emulator.adf')
emulator = Path(os.environ.get('FS_UAE', '/Applications/FS-UAE.app/Contents/MacOS/fs-uae'))
if not image.is_file():
    parser.error('build the UI first: python3 tools/build_ui.py --emulator')
if not emulator.is_file():
    parser.error('FS-UAE not found; set FS_UAE to its executable path')
if not args.kickstart.is_file():
    parser.error('Kickstart file does not exist')
base = ROOT / 'build/fs-uae'
base.mkdir(parents=True, exist_ok=True)
screenshots = ROOT / 'build/screenshots'
screenshots.mkdir(exist_ok=True)
command = [str(emulator), str(ROOT / 'emulator/alf-ui.fs-uae'),
           f'--floppy_drive_0={image}',
           f'--kickstart_file={args.kickstart.resolve()}',
           f'--base-dir={base}', f'--screenshots_output_dir={screenshots}',
           '--fullscreen=0', '--automatic_input_grab=1', '--initial_input_grab=0',
           '--full_keyboard=1',
           '--joystick_port_1=none']
os.execv(str(emulator), command)
