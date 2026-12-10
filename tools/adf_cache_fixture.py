"""Synthetic prepared records for the read-only ADF benchmark, not a USB format.

The bytes are explicitly serialized for 68000 consumption. No compiler, game
files or private library data are needed to prepare this fixture.
"""
import struct
import zlib

OFFSET = 8 * 22 * 512  # Cylinder eight; independent of executable length.
COUNT = 4096
RECORD = struct.Struct('>24s9s13sIIHB10s5sBB')
HEADER_BYTES = 512


def prepared_records():
    genres = (b'ACTION', b'RACING', b'PUZZLE', b'STRATEGY')
    records = bytearray()
    for i in range(COUNT):
        records.extend(RECORD.pack(
            f'Cache Test {i:04d}'.encode('ascii'), f'G{i:07d}'.encode('ascii'),
            b'D01.ADF', (0x12345678 + i * 7919) & 0xffffffff,
            (0xabcdef01 ^ (i * 104729)) & 0xffffffff, 22 + i % 1738,
            1 + i % 3, genres[i % 4], str(1985 + i % 12).encode('ascii'),
            (1, 2, 0, 0)[i % 4], 0))
    return bytes(records)


def seed_benchmark(image):
    """Patch only unused ADF sectors; keep boot checksum/payload unchanged."""
    image = bytearray(image)
    if len(image) != 901120:
        raise ValueError('benchmark requires an 880 KiB ADF')
    executable_end = 512 + struct.unpack_from('>I', image, 16)[0]
    if executable_end > OFFSET:
        raise ValueError('benchmark cache overlaps the executable')
    records = prepared_records()
    if RECORD.size != 74 or OFFSET + HEADER_BYTES + len(records) > len(image):
        raise ValueError('benchmark cache exceeds reserved bounds')
    header = bytearray(HEADER_BYTES)
    struct.pack_into('>8s6I', header, 0, b'ALFCB001', 1, RECORD.size, COUNT,
                     len(records), zlib.crc32(records), 0)
    struct.pack_into('>I', header, 508, zlib.crc32(header[:508]))
    image[OFFSET:OFFSET+HEADER_BYTES] = header
    image[OFFSET+HEADER_BYTES:OFFSET+HEADER_BYTES+len(records)] = records
    return bytes(image)
