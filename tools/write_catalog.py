"""Generate ALFCAT.TXT from ADFs and their local JSON catalog."""
import argparse
from pathlib import Path
from build_ui import USB_CATALOG_GAMES, read_game_catalog


def catalog_text(path):
    """Serialize verified records as ALF2, including both disk fingerprints.

    Paths are resolved by the host builder; the Amiga receives short names
    relative to the launcher folder, not desktop filesystem paths.
    """
    lines = ['ALF2']
    for title, folder, name, disks, crc, sector, sample_crc in read_game_catalog(path, maximum=USB_CATALOG_GAMES):
        if '|' in title:
            raise ValueError('game titles cannot contain the | separator')
        lines.append(f'{title}|{folder or ""}|{name}|{disks}|{crc:08x}|{sector}|{sample_crc:08x}')
    return '\n'.join(lines) + '\n'


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('catalog', type=Path)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    try:
        args.output.write_text(catalog_text(args.catalog), encoding='ascii')
    except (OSError, ValueError) as error:
        parser.exit(1, f'write-catalog: {error}\n')
