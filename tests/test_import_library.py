"""Check real import decisions and preservation of original game bytes."""
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).parents[1] / 'tools'))
import build_ui
import import_library


def adf(marker=1):
    data = bytearray(901120)
    data[:4] = b'DOS\0'
    data[22 * 512] = marker
    value = build_ui.checksum(data[:1024]) ^ 0xffffffff
    data[4:8] = value.to_bytes(4, 'big')
    return bytes(data)


class LibraryImportTests(unittest.TestCase):
    def test_explicit_sets_alternates_and_exclusions(self):
        with tempfile.TemporaryDirectory() as name:
            root = Path(name)
            source = root / 'all'
            source.mkdir()
            (source / 'Game (1991)(Publisher)(Disk 1 of 2)[cr Good].adf').write_bytes(adf())
            (source / 'Game (1991)(Publisher)(Disk 1 of 2)[b].adf').write_bytes(adf(3))
            (source / 'Game (1991)(Publisher)(Disk 2 of 2).adf').write_bytes(adf(2))
            (source / 'Missing (1991)(Publisher)(Disk 2 of 2).adf').write_bytes(adf())
            (source / 'Extended (1991)(Publisher).adf').write_bytes(bytes(1024))
            (source / '._Ignored.adf').write_bytes(bytes(4096))
            report = import_library.plan_library(source, root / 'ALF')
            self.assertEqual(report['adf_files_scanned'], 5)
            self.assertEqual(report['games_selected'], 1)
            self.assertEqual(report['games'][0]['disks'], ['D1 Game.adf', 'D2 Game.adf'])
            self.assertIn('[cr Good]', report['games'][0]['sources'][0]['source'])
            self.assertEqual(len(report['unsupported_files']), 1)
            self.assertEqual(len(report['unavailable_titles']), 1)
            self.assertFalse((root / 'ALF').exists())

    def test_language_tags_cannot_complete_a_different_set(self):
        with tempfile.TemporaryDirectory() as name:
            root = Path(name)
            (root / 'Game (1991)(Pub)(F)(Disk 1 of 2)(A).adf').write_bytes(adf())
            (root / 'Game (1991)(Pub)(D)(Disk 2 of 2)(B).adf').write_bytes(adf(2))
            report = import_library.plan_library(root, root / 'ALF')
            self.assertEqual(report['games_selected'], 0)

    def test_copy_and_resume_preserve_sources_and_reject_changed_destination(self):
        with tempfile.TemporaryDirectory() as name:
            root = Path(name)
            source = root / 'all'
            source.mkdir()
            disk = source / 'Game (1991)(Pub).adf'
            original = adf()
            disk.write_bytes(original)
            report = import_library.plan_library(source, root / 'ALF')
            import_library.copy_library(report, root / 'copy.jsonl')
            copied = root / 'ALF' / report['games'][0]['folder'] / 'D1 Game.adf'
            self.assertEqual(copied.read_bytes(), original)
            self.assertEqual(disk.read_bytes(), original)
            import_library.copy_library(report, root / 'copy.jsonl')
            copied.write_bytes(adf(9))
            with self.assertRaisesRegex(ValueError, 'existing file differs'):
                import_library.copy_library(report, root / 'copy.jsonl')
            self.assertEqual(disk.read_bytes(), original)

    def test_aliases_require_identical_ordered_disk_content(self):
        with tempfile.TemporaryDirectory() as name:
            root = Path(name)
            (root / 'Alpha (1991)(Pub).adf').write_bytes(adf())
            (root / 'Beta (1991)(Pub).adf').write_bytes(adf())
            (root / 'Gamma (1991)(Pub).adf').write_bytes(adf(7))
            report = import_library.plan_library(root, root / 'ALF')
            import_library.deduplicate_aliases(report)
            self.assertEqual(report['games_selected'], 2)
            self.assertEqual(report['content_aliases'][0]['title'], 'Beta')
            self.assertEqual(report['content_aliases'][0]['canonical_title'], 'Alpha')
            self.assertEqual(len(list(root.glob('*.adf'))), 3)

    def test_bootable_tag_is_not_a_bad_dump_marker(self):
        good = {'source': 'Game (1991)(Pub)[bootable].adf'}
        bad = {'source': 'Game (1991)(Pub)[b].adf'}
        self.assertLess(import_library.rank(good), import_library.rank(bad))

    def test_incomplete_plan_is_rejected_before_copy(self):
        with tempfile.TemporaryDirectory() as name:
            root = Path(name)
            (root / 'Game (1991)(Pub).adf').write_bytes(adf())
            report = import_library.plan_library(root, root / 'ALF')
            report['games'][0]['sources'] = []
            with self.assertRaisesRegex(ValueError, 'counts differ'):
                import_library.copy_library(report, root / 'copy.jsonl')
            self.assertFalse((root / 'ALF').exists())

    def test_new_copy_metadata_cleanup_preserves_image_and_unknown_sidecars(self):
        with tempfile.TemporaryDirectory() as name:
            image = Path(name) / 'D01.ADF'
            image.write_bytes(adf())
            sidecar = Path(name) / '._D01.ADF'
            sidecar.write_bytes(b'other user data')
            self.assertFalse(import_library.discard_appledouble(image))
            self.assertTrue(sidecar.exists())
            sidecar.write_bytes(b'\x00\x05\x16\x07\x00\x02\x00\x00' + bytes(4088))
            self.assertTrue(import_library.discard_appledouble(image))
            self.assertFalse(sidecar.exists())
            self.assertEqual(image.read_bytes(), adf())

    def test_space_preflight_has_no_destination_side_effects(self):
        with tempfile.TemporaryDirectory() as name:
            root = Path(name)
            (root / 'Game (1991)(Pub).adf').write_bytes(adf())
            report = import_library.plan_library(root, root / 'ALF')
            with patch.object(import_library.shutil, 'disk_usage') as usage:
                usage.return_value.free = 1024
                with self.assertRaisesRegex(ValueError, 'not enough space'):
                    import_library.copy_library(report, root / 'copy.jsonl')
            self.assertFalse((root / 'ALF').exists())
