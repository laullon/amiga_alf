import importlib.util
from pathlib import Path
import tempfile
import unittest

spec = importlib.util.spec_from_file_location('alf', Path(__file__).parents[1] / 'tools/alf.py')
alf = importlib.util.module_from_spec(spec)
spec.loader.exec_module(alf)


class ProtocolTests(unittest.TestCase):
    def test_select_slot_golden(self):
        data = alf.command_sector('select-slot', 0x1234)
        self.assertEqual(len(data), 512)
        self.assertEqual(data[:11], b'HxCFEDA\0\x04\x34\x12')
        self.assertEqual(data[11:], bytes(501))

    def test_lba_golden(self):
        data = alf.command_sector('set-lba', 0x12345678)
        self.assertEqual(data[:15], b'HxCFEDA\0\x01\x78\x56\x34\x12\xa5\0')
        self.assertEqual(len(data), 512)

    def test_bounds(self):
        for command, value in [('select-slot', -1), ('select-slot', 65536),
                               ('set-lba', -1), ('set-lba', 2**32)]:
            with self.assertRaises(ValueError):
                alf.command_sector(command, value)


class InventoryTests(unittest.TestCase):
    def test_inventory_preserves_files_and_skips_links(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            (root / 'Z.ADF').write_bytes(b'not a disk')
            (root / 'a.adf').write_bytes(bytes(901120))
            (root / 'ignore.hfe').write_bytes(b'')
            (root / 'link.adf').symlink_to(root / 'a.adf')
            first = alf.scan(root)
            self.assertEqual(first, alf.scan(root))
            self.assertEqual([x['path'] for x in first['images']], ['a.adf', 'Z.ADF'])
            self.assertTrue(first['images'][0]['standard_dd_size'])
            self.assertFalse(first['images'][1]['standard_dd_size'])
            self.assertEqual((root / 'Z.ADF').read_bytes(), b'not a disk')

    def test_missing_root(self):
        with tempfile.TemporaryDirectory() as directory:
            with self.assertRaises(FileNotFoundError):
                alf.scan(Path(directory) / 'missing')


if __name__ == '__main__':
    unittest.main()
