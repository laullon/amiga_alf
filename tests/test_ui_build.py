import importlib.util
import json
from pathlib import Path
import subprocess
import struct
import sys
import tempfile
import unittest

spec = importlib.util.spec_from_file_location('build_ui', Path(__file__).parents[1] / 'tools/build_ui.py')
build_ui = importlib.util.module_from_spec(spec)
spec.loader.exec_module(build_ui)


def executable():
    # One four-byte code hunk containing an infinite branch and padding.
    return struct.pack('>9I', 0x3f3, 0, 1, 0, 0, 1, 0x3e9, 1, 0x60fe0000) + struct.pack('>I', 0x3f2)


class BootImageTests(unittest.TestCase):
    def test_disk_header_and_boot_checksum(self):
        image = build_ui.disk_image(bytes(4), executable())
        self.assertEqual(len(image), 901120)
        self.assertEqual(image[:4], b'DOS\0')
        self.assertEqual(build_ui.checksum(image[:1024]), 0xffffffff)
        self.assertEqual(image[512:512+len(executable())], executable())
        self.assertEqual(struct.unpack_from('>I', image, 16)[0], 512)
        self.assertEqual(image[build_ui.LAUNCHER_IDENTITY_OFFSET:512],
                         build_ui.LAUNCHER_IDENTITY)

    def test_reject_oversized_boot_code(self):
        with self.assertRaises(ValueError):
            build_ui.disk_image(bytes(496), executable())

    def test_reject_loader_incompatible_executables(self):
        original = executable()
        for offset, value in [(0, 0), (8, 33), (12, 1), (20, 0), (24, 0x3eb), (28, 2), (36, 0x3f0)]:
            data = bytearray(original)
            struct.pack_into('>I', data, offset, value)
            with self.subTest(offset=offset), self.assertRaises(ValueError):
                build_ui.validate_hunks(data)
        with self.assertRaises(ValueError):
            build_ui.validate_hunks(original[:-1])
        with self.assertRaises(ValueError):
            build_ui.validate_hunks(original + bytes(4))

    def test_relocation_bounds(self):
        header = struct.pack('>9I', 0x3f3, 0, 1, 0, 0, 1, 0x3e9, 1, 0)
        valid = header + struct.pack('>6I', 0x3ec, 1, 0, 0, 0, 0x3f2)
        self.assertEqual(build_ui.validate_hunks(valid)['hunks'], 1)
        bad = bytearray(valid)
        struct.pack_into('>I', bad, 48, 4)
        with self.assertRaises(ValueError):
            build_ui.validate_hunks(bad)

    def test_game_catalog_uses_distinct_cylinder_checksums(self):
        with tempfile.TemporaryDirectory() as temporary:
            directory = Path(temporary)
            image = build_ui.disk_image(bytes(4), executable())
            image = bytearray(image)
            image[22 * 512] = 0x5a
            (directory / 'ONE.ADF').write_bytes(image)
            (directory / 'TWO.ADF').write_bytes(image[:1024] + b'X' + image[1025:])
            manifest = directory / 'catalog.json'
            manifest.write_text(json.dumps({'games': [
                {'title': 'First disk', 'image': 'ONE.ADF'},
                {'title': 'Second disk', 'image': 'TWO.ADF'},
            ]}))
            output = directory / 'catalog.inc'
            self.assertEqual(build_ui.prepare_game_catalog(manifest, output), 2)
            self.assertIn('{"TWO.ADF", UINT32_C(', output.read_text())
            (directory / 'TWO.ADF').write_bytes(image)
            with self.assertRaisesRegex(ValueError, 'indistinguishable from another selectable disk'):
                build_ui.prepare_game_catalog(manifest, output)

    def test_multidisk_catalog_only_requires_disk_one_to_boot(self):
        with tempfile.TemporaryDirectory() as temporary:
            directory = Path(temporary)
            disk1 = bytearray(build_ui.disk_image(bytes(4), executable()))
            disk1[22 * 512] = 0x5a
            (directory / 'DISK1.ADF').write_bytes(disk1)
            (directory / 'DISK2.ADF').write_bytes(bytes(901120))
            catalog = directory / 'catalog.json'
            catalog.write_text(json.dumps({'games': [
                {'title': 'Two disks', 'disks': ['DISK1.ADF', 'DISK2.ADF']},
            ]}))
            output = directory / 'catalog.inc'
            self.assertEqual(build_ui.prepare_game_catalog(catalog, output), 1)
            generated = output.read_text()
            self.assertIn('{"Two disks", "", "", 2, 0, 0}', generated)
            self.assertIn('{"DISK1.ADF", UINT32_C(', generated)
            self.assertNotIn('DISK2.ADF', generated)

    def test_game_folder_targets_folder_but_verifies_boot_disk(self):
        with tempfile.TemporaryDirectory() as temporary:
            directory = Path(temporary)
            folder = directory / 'GAME'
            folder.mkdir()
            image = build_ui.disk_image(bytes(4), executable())
            (folder / 'ONE1.ADF').write_bytes(image)
            second = bytearray(image)
            second[22 * 512] = 0x55
            (folder / 'ONE2.ADF').write_bytes(second)
            manifest = directory / 'catalog.json'
            game = {'title': 'Two disks', 'folder': 'GAME', 'disks': ['ONE1.ADF', 'ONE2.ADF']}
            manifest.write_text(json.dumps({'games': [game]}))
            output = directory / 'catalog.inc'
            self.assertEqual(build_ui.prepare_game_catalog(manifest, output), 1)
            generated = output.read_text()
            self.assertRegex(generated, r'\{"ONE1\.ADF", UINT32_C\(0x[0-9a-f]{8}\), "GAME", 22, UINT32_C\(0x[0-9a-f]{8}\)\}')
            self.assertNotIn('ONE2.ADF', generated)
            game['disks'].reverse()
            manifest.write_text(json.dumps({'games': [game]}))
            with self.assertRaisesRegex(ValueError, 'filename order'):
                build_ui.prepare_game_catalog(manifest, output)

    def test_game_folder_rejects_unlisted_flashfloppy_images_and_subfolders(self):
        with tempfile.TemporaryDirectory() as temporary:
            directory = Path(temporary)
            folder = directory / 'GAME'
            folder.mkdir()
            image = bytearray(build_ui.disk_image(bytes(4), executable()))
            image[22 * 512] = 0x5a
            (folder / 'ONE.ADF').write_bytes(image)
            catalog = directory / 'catalog.json'
            catalog.write_text(json.dumps({'games': [
                {'title': 'One disk', 'folder': 'GAME', 'image': 'ONE.ADF'},
            ]}))
            (folder / 'EXTRA.HFE').write_bytes(bytes(1024))
            with self.assertRaisesRegex(ValueError, 'EXTRA.HFE'):
                build_ui.read_game_catalog(catalog, maximum=8)
            (folder / 'EXTRA.HFE').unlink()
            (folder / '00EMPTY.ADF').touch()
            with self.assertRaisesRegex(ValueError, '00EMPTY.ADF'):
                build_ui.read_game_catalog(catalog, maximum=8)
            (folder / '00EMPTY.ADF').unlink()
            (folder / 'OTHER').mkdir()
            with self.assertRaisesRegex(ValueError, 'OTHER'):
                build_ui.read_game_catalog(catalog, maximum=8)

    def test_game_folder_ignores_macos_resource_files(self):
        with tempfile.TemporaryDirectory() as temporary:
            directory = Path(temporary)
            folder = directory / 'GAME'
            folder.mkdir()
            image = bytearray(build_ui.disk_image(bytes(4), executable()))
            image[22 * 512] = 0x5a
            (folder / 'ONE.ADF').write_bytes(image)
            (folder / '._ONE.ADF').write_bytes(bytes(901120))
            catalog = directory / 'catalog.json'
            catalog.write_text(json.dumps({'games': [
                {'title': 'One disk', 'folder': 'GAME', 'image': 'ONE.ADF'},
            ]}))
            self.assertEqual(len(build_ui.read_game_catalog(catalog, maximum=8)), 1)

    def test_write_catalog_emits_alf2_disk_sample(self):
        with tempfile.TemporaryDirectory() as temporary:
            directory = Path(temporary)
            image = bytearray(build_ui.disk_image(bytes(4), executable()))
            image[22 * 512] = 0x5a
            (directory / 'ONE.ADF').write_bytes(image)
            manifest = directory / 'catalog.json'
            manifest.write_text(json.dumps({'games': [
                {'title': 'One disk', 'image': 'ONE.ADF'},
            ]}))
            output = directory / 'ALFCAT.TXT'
            subprocess.run([sys.executable, str(Path(__file__).parents[1] / 'tools/write_catalog.py'),
                            str(manifest), str(output)], check=True, capture_output=True, text=True)
            lines = output.read_text().splitlines()
            self.assertEqual(lines[0], 'ALF2')
            self.assertRegex(lines[1], r'^One disk\|\|ONE\.ADF\|1\|[0-9a-f]{8}\|22\|[0-9a-f]{8}$')
