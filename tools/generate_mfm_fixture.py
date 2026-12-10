"""Independent Python/binascii vectors for native 68000 emulator tests.

No ROMs, game data or physical floppy captures are embedded.
"""
import binascii
from pathlib import Path

def generate(path):
    def field(data):
        crc = binascii.crc_hqx(bytes([0xa1] * 3) + data, 65535)
        previous, words = 1, [0x4489] * 3
        for byte in data + crc.to_bytes(2, 'big'):
            word = 0
            for bit in range(7, -1, -1):
                value = (byte >> bit) & 1
                word = (word << 2) | ((not previous and not value) << 1) | value
                previous = value
            words.append(word)
        return words
    raw, expected, ends = [], [], []
    for sector in range(9):
        payload = bytearray((i * 73 + (i >> 3) + sector * 31) & 255 for i in range(512))
        if sector == 0:
            payload = bytearray(512)
            payload[:15] = b'HxCFEDA\0FF-3.44'
            payload[33:36] = bytes([8, 0x34, 0x12])
        expected.extend(payload)
        raw += [0xaaaa] * 24 + field(bytes([0xfe, 255, 0, sector, 2]))
        raw += [0xaaaa] * 34 + field(bytes([0xfb]) + payload)
        ends.append(len(raw))
        raw += [0xaaaa] * 20
    period = len(raw)
    raw = (raw * 2)[:8192]
    lines = [f'#define MFM_PERIOD {period}u',
             'static const unsigned int mfm_ends[9] = {' + ','.join(map(str, ends)) + '};']
    for name, kind, values, width in [('mfm_raw', 'uint16_t', raw, 4),
            ('mfm_expected', 'uint8_t', expected, 2)]:
        lines.append(f'static const {kind} {name}[] = {{')
        for start in range(0, len(values), 12):
            lines.append(','.join(f'0x{x:0{width}x}' for x in values[start:start+12]) + ',')
        lines.append('};')
    Path(path).write_text('\n'.join(lines) + '\n')
