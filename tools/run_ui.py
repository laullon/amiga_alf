"""Run the normal native A.L.F. UI disk in local FS-UAE."""
import argparse
import os
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser(description=__doc__)
rom = parser.add_mutually_exclusive_group(required=True)
rom.add_argument('--aros', action='store_true', help='explicitly use built-in AROS; not a KS1.3 test')
rom.add_argument('--kickstart', type=Path, help='path to your Kickstart ROM')
args = parser.parse_args()
image = ROOT / 'build/ALF-UI.adf'
emulator = Path(os.environ.get('FS_UAE', '/Applications/FS-UAE.app/Contents/MacOS/fs-uae'))
if not image.is_file():
    parser.error('build the UI first: python3 tools/build_ui.py')
if not emulator.is_file():
    parser.error('FS-UAE not found; set FS_UAE to its executable path')
if args.kickstart and not args.kickstart.is_file():
    parser.error('Kickstart file does not exist')
base = ROOT / 'build/fs-uae'
base.mkdir(parents=True, exist_ok=True)
screenshots = ROOT / 'build/screenshots'
screenshots.mkdir(exist_ok=True)
command = [str(emulator), str(ROOT / 'emulator/alf-ui.fs-uae'),
           '--kickstart_file=' + ('internal' if args.aros else str(args.kickstart.resolve())),
           f'--base-dir={base}', f'--screenshots_output_dir={screenshots}',
           '--fullscreen=0', '--automatic_input_grab=0', '--initial_input_grab=0',
           '--joystick_port_1=none']
os.execv(str(emulator), command)
