"""Decode three actual 320x256 Amiga bitplanes dumped by the UAE debugger."""
import argparse
from pathlib import Path
import struct
import zlib

# Use the same RGB4 values as the native renderer.
PALETTE_PATH = Path(__file__).resolve().parents[1] / 'amiga/ui/palette.inc'
PALETTE = [int(value, 16) for value in PALETTE_PATH.read_text().strip().split(',')]


def decode(prefix, output, raster_palette=None):
    planes = [Path(f'{prefix}-p{i}.bin').read_bytes() for i in range(3)]
    if any(len(plane) != 10240 for plane in planes):
        raise ValueError('expected three 10240-byte bitplanes (40 bytes x 256 rows)')
    raster = struct.unpack('>2048H', Path(raster_palette).read_bytes()) if raster_palette else None
    rows = bytearray()
    for y in range(256):
        rows.append(0)
        for x in range(320):
            offset, mask = y * 40 + x // 8, 0x80 >> (x % 8)
            index = sum((1 << bit) for bit, plane in enumerate(planes) if plane[offset] & mask)
            color = raster[y * 8 + index] if raster else PALETTE[index]
            rows.extend((((color >> 8) & 15) * 17, ((color >> 4) & 15) * 17, (color & 15) * 17))

    def chunk(kind, data):
        return struct.pack('>I', len(data)) + kind + data + struct.pack('>I', zlib.crc32(kind + data))

    image = b'\x89PNG\r\n\x1a\n'
    image += chunk(b'IHDR', struct.pack('>2I5B', 320, 256, 8, 2, 0, 0, 0))
    image += chunk(b'IDAT', zlib.compress(bytes(rows))) + chunk(b'IEND', b'')
    Path(output).write_bytes(image)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('prefix', help='path prefix before -p0.bin')
    parser.add_argument('output')
    args = parser.parse_args()
    decode(args.prefix, args.output)
