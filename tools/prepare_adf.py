"""Optionally pre-fill a normal launcher ADF from its verified ALFCAT.BIN.

This advanced host step needs Python only, not an Amiga compiler. Normal users
can continue letting ALF prepare its cache on first boot. Only reserved catalog
cache bytes are changed; executable and independent favourite pages survive.
"""
import argparse
import hashlib
import json
from pathlib import Path
import re
import struct
from adf_cache_format import DESCRIPTOR0, DESCRIPTOR1, OFFSET, STRIDE, RECORD, descriptor, pack_records
from build_ui import LAUNCHER_IDENTITY, LAUNCHER_IDENTITY_OFFSET, checksum
from library_names import SHORT_ADF
from packed_catalog import unpack_catalog


def records_from_text(raw):
    """Explicit 74-byte big-endian records, matching the production C parser."""
    lines = raw.decode('ascii').splitlines()
    if not lines or lines[0] != 'ALF3' or not 1 <= len(lines)-1 <= 4096:
        raise ValueError('expected ALF3 with 1 to 4096 games')
    records = bytearray()
    for line in lines[1:]:
        fields = line.split('|')
        if len(line) >= 128 or len(fields) != 10:
            raise ValueError('invalid ALF3 record length/fields')
        title, folder, image, disks, crc, sector, sample, genre, year, fav = fields
        if (not re.fullmatch(r'[ -~]{1,23}', title)
                or not re.fullmatch(r'[A-Z0-9_]{0,8}', folder)
                or not SHORT_ADF.fullmatch(image)
                or not re.fullmatch(r'[0-9]+', disks) or not 1 <= int(disks) <= 99
                or not re.fullmatch(r'[0-9a-fA-F]{8}', crc)
                or not re.fullmatch(r'[0-9]+', sector) or not 22 <= int(sector) < 1760
                or not re.fullmatch(r'[0-9a-fA-F]{8}', sample)
                or not re.fullmatch(r'[A-Z ]{1,9}', genre)
                or not re.fullmatch(r'(?:[0-9]{4})?', year) or fav not in ('0', '1')):
            raise ValueError('invalid ALF3 record')
        category = {'ACTION': 1, 'RACING': 2}.get(genre, 0)
        records.extend(RECORD.pack(title.encode(), folder.encode(), image.encode(),
            int(crc, 16), int(sample, 16), int(sector), int(disks), genre.encode(),
            (year or '-').encode(), category, int(fav)))
    return bytes(records)


def validate_image(image):
    if (len(image) != 901120 or image[LAUNCHER_IDENTITY_OFFSET:512] != LAUNCHER_IDENTITY
            or checksum(image[:1024]) != 0xffffffff):
        raise ValueError('input is not a valid ALF launcher ADF')
    if 512 + struct.unpack_from('>I', image, 16)[0] > DESCRIPTOR0:
        raise ValueError('launcher executable overlaps the reserved cache')


def with_preferences(image, donor):
    """Overlay only the stable preference regions when upgrading a program.

    Both inputs must be ALF images whose code ends before the reserved tracks.
    Old cache descriptors/bodies are never copied. The runtime validates the
    preserved preference roots/pages using their existing version and CRCs.
    """
    validate_image(image);validate_image(donor)
    result=bytearray(image)
    for offset,length in ((78848,150528),(236544,512),(242176,512)):
        result[offset:offset+length]=donor[offset:offset+length]
    return bytes(result)


def prepare(image, catalog, compressed=True, preferences_from=None):
    validate_image(image)
    if preferences_from is not None:image=with_preferences(image,preferences_from)
    raw = unpack_catalog(catalog)  # Host verifies block CRCs and the source ID.
    records = records_from_text(raw)
    identifier = hashlib.sha256(raw).digest()
    result = bytearray(image)
    # Clear both old descriptors/banks, then commit exactly one prepared bank.
    for header, body in ((DESCRIPTOR0, OFFSET), (DESCRIPTOR1, OFFSET+STRIDE)):
        result[header:header+512] = bytes(512)
        result[body:body+4096*RECORD.size] = bytes(4096*RECORD.size)
    body, lengths = pack_records(records, compressed)
    result[OFFSET:OFFSET+len(body)] = body
    count = len(records)//RECORD.size
    result[DESCRIPTOR0:DESCRIPTOR0+512] = descriptor(0, count, 1, identifier, lengths)
    return bytes(result), {'games': count, 'record_bytes': len(records), 'stored_bytes': len(body), 'cache_codec': 'lz4' if lengths else 'raw', 'source_id': identifier.hex(),
                           'adf_sha256': hashlib.sha256(result).hexdigest(),
                           'catalog_sha256': hashlib.sha256(catalog).hexdigest()}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('adf', type=Path)
    parser.add_argument('catalog', type=Path)
    parser.add_argument('output', type=Path)
    parser.add_argument('--preferences-from', type=Path, help='preserve settings from an older tested ADF while upgrading its program')
    args = parser.parse_args()
    try:
        if args.output.resolve() in (args.adf.resolve(), args.catalog.resolve()):
            raise ValueError('write a separate output ADF; retain the originals')
        image, report = prepare(args.adf.read_bytes(), args.catalog.read_bytes(), preferences_from=args.preferences_from.read_bytes() if args.preferences_from else None)
        args.output.write_bytes(image)
        print(json.dumps(report, indent=2))
    except (OSError, ValueError) as error:
        parser.exit(1, f'prepare-adf: {error}\n')


if __name__ == '__main__':
    main()
