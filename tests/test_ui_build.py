import importlib.util
import json
from pathlib import Path
import subprocess
import struct
import sys
import tempfile
import unittest
import zlib

sys.path.insert(0, str(Path(__file__).parents[1] / 'tools'))

spec = importlib.util.spec_from_file_location('build_ui', Path(__file__).parents[1] / 'tools/build_ui.py')
build_ui = importlib.util.module_from_spec(spec)
spec.loader.exec_module(build_ui)
fixture_spec = importlib.util.spec_from_file_location('adf_cache_fixture',
    Path(__file__).parents[1] / 'tools/adf_cache_fixture.py')
cache_fixture = importlib.util.module_from_spec(fixture_spec)
fixture_spec.loader.exec_module(cache_fixture)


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

    def test_official_payload_must_preserve_cache_tracks(self):
        words = build_ui.CACHE_DESCRIPTOR0 // 4
        payload = struct.pack('>8I', 0x3f3, 0, 1, 0, 0, words, 0x3e9, words)
        payload += bytes(words*4) + struct.pack('>I', 0x3f2)
        with self.assertRaisesRegex(ValueError, 'reserved cache'):
            build_ui.disk_image(bytes(4), payload)
        # Read-only emulator diagnostics may embed a full source fixture;
        # their payload size makes them ineligible for persistent-cache writes.
        self.assertEqual(len(build_ui.disk_image(bytes(4), payload, reserve_cache=False)), 901120)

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

    def test_write_catalog_emits_alf3_metadata_and_disk_sample(self):
        with tempfile.TemporaryDirectory() as temporary:
            directory = Path(temporary)
            image = bytearray(build_ui.disk_image(bytes(4), executable()))
            image[22 * 512] = 0x5a
            (directory / 'ONE.ADF').write_bytes(image)
            manifest = directory / 'catalog.json'
            manifest.write_text(json.dumps({'games': [
                {'title': 'One disk', 'image': 'ONE.ADF'},
            ]}))
            output = directory / 'ALFCAT.BIN'
            subprocess.run([sys.executable, str(Path(__file__).parents[1] / 'tools/write_catalog.py'),
                            str(manifest), str(output)], check=True, capture_output=True, text=True)
            from packed_catalog import unpack_catalog
            lines = unpack_catalog(output.read_bytes()).decode('ascii').splitlines()
            self.assertEqual(lines[0], 'ALF3')
            self.assertRegex(lines[1], r'^One disk\|\|ONE\.ADF\|1\|[0-9a-f]{8}\|22\|[0-9a-f]{8}\|UNKNOWN\|\|0$')

    def test_shared_boot_cylinders_require_a_distinguishing_sector(self):
        with tempfile.TemporaryDirectory() as temporary:
            directory = Path(temporary)
            first = bytearray(build_ui.disk_image(bytes(4), executable()))
            first[100 * 512] = 0x11
            second = bytearray(first)
            second[100 * 512] = 0x22
            (directory / 'ONE.ADF').write_bytes(first)
            (directory / 'TWO.ADF').write_bytes(second)
            catalog = directory / 'catalog.json'
            catalog.write_text(json.dumps({'games': [
                {'title': 'First', 'image': 'ONE.ADF'},
                {'title': 'Second', 'image': 'TWO.ADF'},
            ]}))
            records = build_ui.read_game_catalog(catalog, maximum=64)
            self.assertEqual(records[0][4], records[1][4])
            self.assertEqual(records[0][5], 100)
            self.assertNotEqual(records[0][6], records[1][6])
            (directory / 'TWO.ADF').write_bytes(first)
            # Identical first disks across separate releases are valid media
            # equivalents; they receive the same pair of fingerprints.
            records = build_ui.read_game_catalog(catalog, maximum=64)
            self.assertEqual(records[0][4:], records[1][4:])
            # A disk set containing two identical copies is still ambiguous.
            catalog.write_text(json.dumps({'games': [
                {'title': 'Repeated disks', 'disks': ['ONE.ADF', 'TWO.ADF']},
            ]}))
            with self.assertRaisesRegex(ValueError, 'indistinguishable'):
                build_ui.read_game_catalog(catalog, maximum=64)


class AdfCacheBenchmarkTests(unittest.TestCase):
    def test_prepared_cache_is_in_sectors_outside_boot_and_executable(self):
        base = build_ui.disk_image(bytes(4), executable())
        seeded = cache_fixture.seed_benchmark(base)
        offset = cache_fixture.OFFSET
        self.assertEqual(len(seeded), 901120)
        desc = cache_fixture.DESCRIPTOR0
        self.assertEqual(seeded[:desc], base[:desc])
        self.assertEqual(build_ui.checksum(seeded[:1024]), 0xffffffff)
        header = seeded[desc:desc+512]
        magic, version, width, count, size = struct.unpack_from('>8s4I', header)
        self.assertEqual((magic, version, width, count, size),
                         (b'ALFCACH3', 3, 74, 4096, 303104))
        self.assertEqual(header[24:56], cache_fixture.source_id())
        self.assertEqual(zlib.crc32(header[:508]), struct.unpack_from('>I', header, 508)[0])
        from adf_cache_format import image_records
        records = image_records(seeded)
        self.assertEqual(records, cache_fixture.prepared_records())
        self.assertEqual(seeded[desc+512:offset], base[desc+512:offset])
        self.assertEqual(seeded[offset+size:], base[offset+size:])
        entries = list(cache_fixture.RECORD.iter_unpack(records))
        self.assertEqual(len(entries), 4096)
        for i, entry in enumerate(entries):
            self.assertEqual(entry[0].rstrip(b'\0'), f'Cache Test {i:04d}'.encode())
            self.assertEqual(entry[1].rstrip(b'\0'), f'G{i:07d}'.encode())
            self.assertTrue(22 <= entry[5] < 1760)

    def test_reject_executable_overlap_and_wrong_image_size(self):
        base = bytearray(build_ui.disk_image(bytes(4), executable()))
        with self.assertRaises(ValueError):
            cache_fixture.seed_benchmark(base[:-1])
        struct.pack_into('>I', base, 16, cache_fixture.DESCRIPTOR0)
        with self.assertRaisesRegex(ValueError, 'overlaps'):
            cache_fixture.seed_benchmark(base)

    def test_benchmark_cannot_enter_the_official_or_probe_build(self):
        for emulator, smoke, probe in [(False, False, False), (True, False, False), (True, True, True)]:
            with self.subTest(emulator=emulator, smoke=smoke, probe=probe):
                with self.assertRaisesRegex(ValueError, 'requires --emulator --smoke'):
                    build_ui.build(Path('/unused'), emulator=emulator, smoke=smoke,
                                   probe=probe, adf_cache_benchmark=True)
