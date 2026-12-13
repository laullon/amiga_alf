"""Synthetic prepared records for the read-only ADF benchmark, not a USB format.

The bytes are explicitly serialized for 68000 consumption. No compiler, game
files or private library data are needed to prepare this fixture.
"""
import struct
import hashlib
import zlib

from adf_cache_format import DESCRIPTOR0, DESCRIPTOR1, OFFSET, STRIDE, RECORD, descriptor, pack_records
COUNT = 4096
HEADER_BYTES = 512


def prepared_records(count=COUNT):
    genres = (b'ACTION', b'RACING', b'PUZZLE', b'STRATEGY')
    records = bytearray()
    for i in range(count):
        records.extend(RECORD.pack(
            f'Cache Test {i:04d}'.encode('ascii'), f'G{i:07d}'.encode('ascii'),
            b'D01.ADF', (0x12345678 + i * 7919) & 0xffffffff,
            (0xabcdef01 ^ (i * 104729)) & 0xffffffff, 22 + i % 1738,
            1 + i % 3, genres[i % 4], str(1985 + i % 12).encode('ascii'),
            (1, 2, 0, 0)[i % 4], 0))
    return bytes(records)


def source_id(count=COUNT):
    """The synthetic source uses the same canonical ALF3 grammar as real USBs."""
    lines = ['ALF3']
    for entry in RECORD.iter_unpack(prepared_records(count)):
        title, folder, image, crc, sample_crc, sector, disks, genre, year, category, favourite = entry
        text = lambda value: value.split(b'\0', 1)[0].decode('ascii')
        lines.append(f'{text(title)}|{text(folder)}|{text(image)}|{disks}|{crc:08x}|{sector}|{sample_crc:08x}'
                     f'|{text(genre)}|{text(year)}|{favourite}')
    return hashlib.sha256(('\n'.join(lines)+'\n').encode('ascii')).digest()


def seed_benchmark(image, count=COUNT, compressed=True, records=None, identifier=None):
    """Seed one committed bank; this optional developer fixture patches DATA."""
    image = bytearray(image)
    if len(image) != 901120:
        raise ValueError('benchmark requires an 880 KiB ADF')
    executable_end = 512 + struct.unpack_from('>I', image, 16)[0]
    if executable_end > DESCRIPTOR0:
        raise ValueError('benchmark cache overlaps the executable')
    records = records if records is not None else prepared_records(count)
    count = len(records)//RECORD.size
    identifier = identifier if identifier is not None else source_id(count)
    body, lengths = pack_records(records, compressed)
    if RECORD.size != 74 or OFFSET + STRIDE + len(records) > len(image):
        raise ValueError('benchmark cache exceeds reserved bounds')
    image[DESCRIPTOR0:DESCRIPTOR0+512] = descriptor(0, count, 1, identifier, lengths)
    image[OFFSET:OFFSET+len(body)] = body
    return bytes(image)
