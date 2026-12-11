"""Readable physical names must not change compact launch/favourite identities."""
import copy
import json
from pathlib import Path
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).parents[1] / 'tools'))
import build_ui
import library_names
import rename_library
import write_catalog
from test_import_library import adf


class LibraryNamesTests(unittest.TestCase):
    def test_long_title_sanitization_and_large_set_order(self):
        names = library_names.readable_disk_names('Lemmings 2: The Tribes / Deluxe?', 12)
        self.assertEqual(names[0], 'D01 Lemmings 2 The Tribes Deluxe.adf')
        self.assertEqual(names, sorted(names, key=str.casefold))
        self.assertTrue(all(map(library_names.valid_disk_name, names)))
        self.assertEqual(library_names.readable_disk_names('Turrican II', 2),
                         ['D1 Turrican II.adf', 'D2 Turrican II.adf'])
        self.assertEqual(len(library_names.readable_disk_names('a'*300, 1)[0]), 255)
        for name in ('../GAME.ADF', 'x/y.adf', 'x\\y.adf', '.hidden.adf', 'x?.adf', 'a\n.adf'):
            self.assertFalse(library_names.valid_disk_name(name))

    def layout(self, root):
        folder = root / 'ALF' / 'GAME1234'
        folder.mkdir(parents=True)
        (folder / 'D01.ADF').write_bytes(adf())
        (folder / 'D02.ADF').write_bytes(adf(2))
        entry = {'title': 'Short UI title', 'folder': folder.name,
                 'disks': ['D01.ADF', 'D02.ADF']}
        manifest = {'directory': str(root / 'ALF'), 'games': [entry]}
        report = {'destination': manifest['directory'], 'games': [
            {**entry, 'source_title': 'Full Game Title Longer Than The Menu'}]}
        path = root / 'manifest.json'
        path.write_text(json.dumps(manifest))
        return folder, manifest, report, path

    def test_rename_resume_rollback_and_canonical_records_unchanged(self):
        with tempfile.TemporaryDirectory() as name:
            root = Path(name)
            folder, manifest, report, path = self.layout(root)
            before = write_catalog.catalog_text(path)
            plan = rename_library.plan_names(report, manifest)
            self.assertEqual(plan['after']['games'][0]['boot_key'], 'D01.ADF')
            self.assertEqual(plan['changes'][0]['new'], 'D1 Full Game Title Longer Than The Menu.adf')
            journal = root / 'rename.jsonl'
            after = rename_library.apply_names(plan, journal)
            path.write_text(json.dumps(after))
            self.assertEqual(before, write_catalog.catalog_text(path))
            self.assertEqual(rename_library.apply_names(plan, journal), after)
            # Simulate interruption after the rename, with only intent persisted.
            rows = [json.loads(row) for row in journal.read_text().splitlines()]
            journal.write_text(''.join(json.dumps(row)+'\n' for row in rows if row['state']=='intent'))
            rename_library.apply_names(plan, journal)
            rename_library.apply_names(plan, journal, rollback=True)
            self.assertEqual((folder / 'D01.ADF').read_bytes(), adf())
            self.assertEqual((folder / 'D02.ADF').read_bytes(), adf(2))

    def test_conflict_preflight_and_post_rename_edits_never_overwritten(self):
        with tempfile.TemporaryDirectory() as name:
            root = Path(name)
            folder, manifest, report, _ = self.layout(root)
            plan = rename_library.plan_names(report, manifest)
            target = folder / plan['changes'][1]['new']
            target.write_bytes(adf(3))
            with self.assertRaisesRegex(ValueError, 'conflicting'):
                rename_library.apply_names(plan, root / 'journal')
            self.assertTrue((folder / 'D01.ADF').exists())
            target.unlink()
            journal = root / 'journal'
            rename_library.apply_names(plan, journal)
            target.write_bytes(adf(4))
            with self.assertRaisesRegex(ValueError, 'changed since'):
                rename_library.apply_names(plan, journal, rollback=True)
            self.assertEqual(target.read_bytes(), adf(4))

    def test_case_collisions_and_root_long_names_rejected(self):
        with tempfile.TemporaryDirectory() as name:
            root = Path(name)
            folder, manifest, _, path = self.layout(root)
            manifest['games'][0]['disks'] = ['D01.ADF', 'd01.adf']
            path.write_text(json.dumps(manifest))
            with self.assertRaisesRegex(ValueError, 'duplicate'):
                build_ui.read_game_catalog(path, 8)
            entry = {'title': 'Root', 'image': 'D1 Long Title.adf'}
            path.write_text(json.dumps({'games':[entry]}))
            with self.assertRaisesRegex(ValueError, 'root launches'):
                build_ui.read_game_catalog(path, 8)

    def test_partially_readable_set_keeps_unchanged_disks(self):
        with tempfile.TemporaryDirectory() as name:
            root = Path(name)
            folder, manifest, report, _ = self.layout(root)
            title = report['games'][0]['source_title']
            first = library_names.readable_disk_names(title, 2)[0]
            (folder/'D01.ADF').rename(folder/first)
            manifest['games'][0]['disks'][0] = first
            manifest['games'][0]['boot_key'] = 'D01.ADF'
            plan = rename_library.plan_names(report, manifest)
            self.assertEqual(len(plan['changes']), 1)
            rename_library.apply_names(plan, root/'journal')
            self.assertEqual((folder/first).read_bytes(), adf())

    def test_custom_short_key_survives_rename_and_root_cannot_fake_it(self):
        self.assertEqual(library_names.boot_key({'folder':'GAME'}, ['BOOT.ADF']), 'BOOT.ADF')
        self.assertEqual(library_names.boot_key({'folder':'GAME', 'boot_key':'BOOT.ADF'},
                                               ['D1 Long Game.adf']), 'BOOT.ADF')
        with self.assertRaisesRegex(ValueError, 'root launches'):
            library_names.boot_key({}, ['D1 Long Game.adf'])
