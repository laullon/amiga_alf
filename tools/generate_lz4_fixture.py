"""Synthetic independent LZ4/CRC vectors for the native emulator tests."""
from pathlib import Path
import random,zlib
from packed_catalog import compress_block

def generate(path):
    rng=random.Random(741)
    raws=[b'',b'A',b'ABCDE',bytes(range(32)),b'A'*16384,(b'AB'*8192),
          (b'ABC'*5462)[:16384],b'ABCD'*4096,bytes(range(256))*64,
          rng.randbytes(16384),rng.randbytes(280)+b'xyz'*1000]
    raws += [bytes(range(n)) for n in range(2,22)]
    packed=bytearray();rows=[]
    for raw in raws:
        data=compress_block(raw);rows.append((len(packed),len(data),len(raw),zlib.crc32(raw)));packed.extend(data)
    lines=['static const uint8_t lz4_fixture[] = {']
    for i in range(0,len(packed),16):lines.append(','.join(str(x) for x in packed[i:i+16])+',')
    lines += ['};','static const uint32_t lz4_cases[][4] = {']
    lines += ['{'+','.join(str(x)+'u' for x in row)+'},' for row in rows]
    lines += ['};']
    Path(path).write_text('\n'.join(lines)+'\n')
