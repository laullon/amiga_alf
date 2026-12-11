"""Generate ALFCAT.BIN from ADFs and their local JSON catalog."""
import argparse
from pathlib import Path
import json
import re
from packed_catalog import pack_catalog
from build_ui import USB_CATALOG_BYTES, USB_CATALOG_GAMES, read_game_catalog


def catalog_text(path):
    """Serialize verified records as ALF3, including both disk fingerprints.

    Paths are resolved by the host builder. Folder launches receive a short
    folder and stable boot key; physical disk names may be long. Root launches
    still receive an actual short filename. No FAT alias guessing is involved.
    """
    lines = ['ALF3']
    records = read_game_catalog(path, maximum=USB_CATALOG_GAMES)
    metadata = json.loads(path.read_text())['games']
    for record, entry in zip(records, metadata):
        title, folder, name, disks, crc, sector, sample_crc = record
        if '|' in title:
            raise ValueError('game titles cannot contain the | separator')
        genre = entry.get('genre', 'UNKNOWN')
        year = str(entry.get('year', ''))
        favourite = entry.get('favourite', False)
        if not isinstance(genre, str) or not re.fullmatch(r'[A-Z ]{1,9}', genre):
            raise ValueError('genre must be 1 to 9 uppercase letters/spaces')
        if year and not re.fullmatch(r'[0-9]{4}', year):
            raise ValueError('year must be four digits or omitted')
        if not isinstance(favourite, bool):
            raise ValueError('favourite must be true or false')
        lines.append(f'{title}|{folder or ""}|{name}|{disks}|{crc:08x}|{sector}|{sample_crc:08x}'
                     f'|{genre}|{year}|{int(favourite)}')
    text = '\n'.join(lines) + '\n'
    if len(text) > USB_CATALOG_BYTES:
        raise ValueError(f'catalog exceeds {USB_CATALOG_BYTES} bytes')
    return text


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('catalog', type=Path)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    try:
        args.output.write_bytes(pack_catalog(catalog_text(args.catalog).encode('ascii')))
    except (OSError, ValueError) as error:
        parser.exit(1, f'write-catalog: {error}\n')
