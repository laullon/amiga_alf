"""Read-only A.L.F. phase-zero experiments; no device transport."""
import argparse
import json
from pathlib import Path
import struct

# Direct execution and import-based tests both resolve the local inspector.
import sys
sys.path.insert(0, str(Path(__file__).resolve().parent))
from hxc import inspect_config

SIGNATURE = b'HxCFEDA\0'


def command_sector(command, value):
    """Encode stock FF sector-zero payload, excluding MFM framing/CRC."""
    if command == 'select-slot':
        if not 0 <= value <= 0xffff:
            raise ValueError('slot must fit unsigned 16 bits')
        code, params = 4, struct.pack('<H', value)
    elif command == 'set-lba':
        if not 0 <= value <= 0xffffffff:
            raise ValueError('LBA must fit unsigned 32 bits')
        # A5 matches the upstream selector; zero sector count uses FF default.
        code, params = 1, struct.pack('<I', value) + b'\xa5\x00'
    else:
        raise ValueError('unsupported command')
    return (SIGNATURE + bytes([code]) + params).ljust(512, b'\0')


def scan(root):
    root = Path(root).resolve(strict=True)
    if not root.is_dir():
        raise ValueError('library root must be a directory')
    entries = []
    # Do not follow symlinked directories or files outside the collection.
    for path in root.rglob('*'):
        relative = path.relative_to(root)
        if any((root.joinpath(*relative.parts[:i])).is_symlink()
               for i in range(1, len(relative.parts) + 1)):
            continue
        if path.suffix.lower() != '.adf' or not path.is_file():
            continue
        size = path.stat().st_size
        entries.append({'path': relative.as_posix(), 'title': path.stem,
                        'size': size, 'standard_dd_size': size == 901120})
    entries.sort(key=lambda e: (e['path'].casefold(), e['path']))
    return {'schema': 'alf.inventory.v0', 'images': entries,
            'notes': ['Individual images; no inferred multidisk groups.',
                      'Size check is not disk-content or bootability validation.']}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    sub = parser.add_subparsers(dest='action', required=True)
    sub.add_parser('scan').add_argument('root')
    sub.add_parser('inspect-hxc').add_argument('config')
    cmd = sub.add_parser('command')
    cmd.add_argument('command', choices=['select-slot', 'set-lba'])
    cmd.add_argument('value', type=lambda v: int(v, 0))
    args = parser.parse_args()
    try:
        if args.action == 'scan':
            print(json.dumps(scan(args.root), indent=2, ensure_ascii=False))
        elif args.action == 'inspect-hxc':
            print(json.dumps(inspect_config(args.config), indent=2))
        else:
            print(command_sector(args.command, args.value).hex())
    except (OSError, ValueError) as error:
        parser.exit(2, f'alf: {error}\n')


if __name__ == '__main__':
    main()
