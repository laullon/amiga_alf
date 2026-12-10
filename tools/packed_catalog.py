"""Portable ALZ2 writer: independent 16 KiB raw-LZ4 blocks, CRC-32 per block.

No third-party Python package or native library is needed. The match-chain
search is deterministic; output is compatible with the LZ4 block specification.
"""
from collections import defaultdict, deque
import struct
import hashlib
import zlib
BLOCK = 16384
PACKED_MAX = BLOCK + BLOCK // 255 + 16
RAW_MAX = 512 * 1024
HEADER_BYTES = 64
FILE_MAX = HEADER_BYTES + 32 * (8 + PACKED_MAX)

def _compress_block(data, minimum):
    out, chains = bytearray(), defaultdict(lambda: deque(maxlen=256))
    anchor = position = 0
    size = len(data)
    def extension(length):
        while length >= 255:
            out.append(255); length -= 255
        out.append(length)
    while position <= size - 12:
        key = data[position:position + 4]
        best, distance = 0, 0
        for candidate in reversed(chains[key]):
            length, maximum = 4, size - 5 - position
            while length < maximum and data[candidate + length] == data[position + length]:
                length += 1
            if length > best:
                best, distance = length, position - candidate
                if length == maximum: break
        if best < minimum:
            chains[key].append(position); position += 1; continue
        literals = position - anchor
        out.append((min(literals, 15) << 4) | min(best - 4, 15))
        if literals >= 15: extension(literals - 15)
        out.extend(data[anchor:position])
        out.extend(struct.pack('<H', distance))
        if best >= 19: extension(best - 19)
        stop = position + best
        for at in range(position, min(stop, size - 11)):
            chains[data[at:at+4]].append(at)
        position = anchor = stop
    literals = size - anchor
    out.append(min(literals, 15) << 4)
    if literals >= 15: extension(literals - 15)
    out.extend(data[anchor:])
    return bytes(out)

def compress_block(data):
    # Greedy four-byte matches can split useful literal/match runs. Trying
    # three minimum lengths is cheap on the host and deterministic everywhere.
    return min((_compress_block(data, minimum) for minimum in (4, 5, 6)), key=len)

def decompress_block(data, expected):
    out, position = bytearray(), 0
    def length(base):
        nonlocal position
        if base == 15:
            while True:
                if position == len(data): raise ValueError('truncated LZ4 length')
                extra = data[position]; position += 1; base += extra
                if base > BLOCK: raise ValueError('LZ4 length exceeds block')
                if extra != 255: break
        return base
    while position < len(data):
        token = data[position]; position += 1
        count = length(token >> 4)
        if count > len(data)-position or count > expected-len(out): raise ValueError('LZ4 literal bounds')
        out.extend(data[position:position+count]); position += count
        if position == len(data):
            if len(out) != expected: raise ValueError('LZ4 output length')
            return bytes(out)
        if len(data)-position < 2: raise ValueError('truncated LZ4 offset')
        offset = data[position] | data[position+1] << 8; position += 2
        if not offset or offset > len(out): raise ValueError('invalid LZ4 offset')
        count = length(token & 15) + 4
        if count > expected-len(out): raise ValueError('LZ4 match bounds')
        for _ in range(count): out.append(out[-offset])
    raise ValueError('missing final LZ4 sequence')

def pack_catalog(raw):
    if not 1 <= len(raw) <= RAW_MAX: raise ValueError('catalog size outside limit')
    count = (len(raw) + BLOCK - 1) // BLOCK
    out = bytearray(HEADER_BYTES)
    struct.pack_into('>4sIHH', out, 0, b'ALZ2', len(raw), BLOCK, count)
    out[12:44] = hashlib.sha256(raw).digest()
    struct.pack_into('>I', out, 60, zlib.crc32(out[:60]))
    for start in range(0, len(raw), BLOCK):
        block = raw[start:start+BLOCK]
        packed = compress_block(block)
        assert len(packed) <= PACKED_MAX
        out.extend(struct.pack('>HHI', len(block), len(packed), zlib.crc32(block)))
        out.extend(packed)
    return bytes(out)

def catalog_header(data):
    """Validate the cheap fixed header; ID labels canonical source content."""
    if len(data) < HEADER_BYTES: raise ValueError('truncated ALZ2 header')
    magic, size, block, count = struct.unpack_from('>4sIHH', data)
    if (magic != b'ALZ2' or not 1 <= size <= RAW_MAX or block != BLOCK
            or count != (size+BLOCK-1)//BLOCK or any(data[44:60])
            or zlib.crc32(data[:60]) != struct.unpack_from('>I', data, 60)[0]
            or not any(data[12:44])):
        raise ValueError('invalid ALZ2 header')
    return size, count, bytes(data[12:44])

def unpack_catalog(data):
    size, count, source_id = catalog_header(data)
    out, position = bytearray(), HEADER_BYTES
    for _ in range(count):
        if len(data)-position < 8: raise ValueError('truncated ALZ2 block header')
        raw, packed, crc = struct.unpack_from('>HHI', data, position); position += 8
        if raw != min(BLOCK, size-len(out)) or not 1 <= packed <= PACKED_MAX or packed > len(data)-position:
            raise ValueError('invalid ALZ2 block lengths')
        block = decompress_block(data[position:position+packed], raw); position += packed
        if zlib.crc32(block) != crc: raise ValueError('ALZ2 block CRC mismatch')
        out.extend(block)
    if position != len(data) or len(out) != size: raise ValueError('ALZ2 trailing/missing bytes')
    if hashlib.sha256(out).digest() != source_id: raise ValueError('ALZ2 source ID mismatch')
    return bytes(out)
