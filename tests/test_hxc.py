import importlib.util
from pathlib import Path
import struct
import tempfile
import unittest

spec = importlib.util.spec_from_file_location('hxc', Path(__file__).parents[1] / 'tools/hxc.py')
hxc = importlib.util.module_from_spec(spec)
spec.loader.exec_module(hxc)


def fixture(drives=1):
    # Synthetic layout: header sector 0, map sector 1, records from sector 2.
    data = bytearray(2048)
    data[:12] = b'HXCFECFGV2.0\0'
    data[29] = 4
    struct.pack_into('<6I', data, 64, 1, 4, 2, drives, 1, 0)
    data[512] = 0x50  # slots 1 and 3; firmware forces slot zero separately
    for slot in (1, 3):
        for drive in range(drives):
            struct.pack_into('<3sBII52s', data, 1024 + (slot * drives + drive) * 64,
                             b'ADF', 1, 0x12345678 + drive, 901120,
                             f'Disk {slot}{chr(65+drive)}'.encode())
    return data


class HxcTests(unittest.TestCase):
    def test_sparse_slots_and_byte_order(self):
        result = hxc.inspect_bytes(fixture())
        self.assertEqual([x['slot'] for x in result['assigned_slots']], [0, 1, 3])
        record = result['assigned_slots'][1]['drives'][0]
        self.assertEqual(record['first_cluster'], 0x12345678)
        self.assertEqual(record['size'], 901120)
        self.assertEqual(record['name'], 'Disk 1A')
        self.assertTrue(result['startup_slot_zero'])
        self.assertEqual(result['selected_slot'], 1)

    def test_two_drive_stride(self):
        result = hxc.inspect_bytes(fixture(2))
        self.assertEqual(result['assigned_slots'][2]['drives'][1]['name'], 'Disk 3B')
        self.assertEqual(result['assigned_slots'][2]['drives'][1]['first_cluster'], 0x12345679)

    def test_read_only_file(self):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / 'HXCSDFE.CFG'
            data = fixture()
            path.write_bytes(data)
            hxc.inspect_config(path)
            self.assertEqual(path.read_bytes(), data)

    def test_reject_malformed_regions_and_modes(self):
        bad = []
        data = fixture(); data[9] = ord('1'); bad.append(data)
        data = fixture(); data[31] = 1; bad.append(data)
        for offset, value in [(64, 0), (64, 100000), (68, 0), (68, 1001),
                              (72, 1), (76, 0), (76, 3)]:
            data = fixture(); struct.pack_into('<I', data, offset, value); bad.append(data)
        bad.extend([fixture()[:100], fixture()[:1100]])
        for data in bad:
            with self.subTest(header=data[:88]), self.assertRaises(ValueError):
                hxc.inspect_bytes(data)

    def test_invalid_selection_and_nonascii_names_reported(self):
        data = fixture()
        struct.pack_into('<I', data, 80, 2)
        data[1024 + 64 + 12] = 0xff
        result = hxc.inspect_bytes(data)
        self.assertIn('Selected slot is outside the assigned slot set.', result['warnings'])
        self.assertTrue(result['assigned_slots'][1]['drives'][0]['name_hex'].startswith('ff'))

    def test_file_size_limit(self):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / 'oversized.cfg'
            with path.open('wb') as stream:
                stream.truncate(hxc.MAX_CONFIG_SIZE + 1)
            with self.assertRaises(ValueError):
                hxc.inspect_config(path)
