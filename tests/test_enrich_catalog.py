"""Genre changes must preserve launch data, saved stars and freshness labels."""
import json
from pathlib import Path
import sys
import unittest
sys.path.insert(0,str(Path(__file__).parents[1]/'tools'))
import enrich_catalog
from packed_catalog import pack_catalog,unpack_catalog
from prepare_adf import prepare
from test_ui_build import executable
import build_ui


class EnrichCatalogTests(unittest.TestCase):
    def test_title_normalization_and_year_disambiguation(self):
        self.assertEqual(enrich_catalog.title_key('Example II, The v1.05r4'),enrich_catalog.title_key('The Example 2'))
        manifest={'games':[{'title':'Legend','folder':'GAME','year':'1992','image':'D01.ADF'}]}
        plan={'games':[{'folder':'GAME','source_title':'Legend v1.01'}]}
        facts=[{'title':'Legend','genre':'RPG','year':'1992'}, {'title':'Legend','genre':'STRATEGY','year':'1990'}]
        updated,report=enrich_catalog.assign_genres(manifest,plan,facts)
        self.assertEqual(updated['games'][0]['genre'],'RPG')
        self.assertNotIn('genre',manifest['games'][0])
        facts[1]['year']='1992'
        updated,report=enrich_catalog.assign_genres(manifest,plan,facts)
        self.assertEqual(updated['games'][0]['genre'],'OTHER')
        self.assertEqual(report['unresolved'][0]['candidates'],['RPG','STRATEGY'])

    def test_metadata_repack_keeps_all_launch_fields_and_changes_id(self):
        raw=b'ALF3\nTitle|GAME|D01.ADF|2|1234abcd|22|87654321|UNKNOWN|1991|0\n'
        old=pack_catalog(raw)
        game={'title':'Title','folder':'GAME','disks':['D1 Title.adf','D2 Title.adf'],
              'boot_key':'D01.ADF','genre':'PLATFORM','year':'1991','favourite':False}
        packed=enrich_catalog.repack_metadata({'games':[game]},old)
        before=raw.decode().splitlines()[1].split('|')
        after=unpack_catalog(packed).decode().splitlines()[1].split('|')
        self.assertEqual(before[:7],after[:7]);self.assertEqual(after[7],'PLATFORM')
        self.assertNotEqual(old[12:44],packed[12:44])
        game['folder']='OTHER'
        with self.assertRaisesRegex(ValueError,'identity'):
            enrich_catalog.repack_metadata({'games':[game]},old)

    def test_actual_preference_bytes_survive_a_genre_cache_rebuild(self):
        image=bytearray(build_ui.disk_image(bytes(4),executable()))
        image[78848:78853]=b'STARS';image[236544:236549]=b'ROOT!'
        raw=b'ALF3\nTitle|GAME|D01.ADF|1|1234abcd|22|87654321|RACING|1991|0\n'
        ready,_=prepare(image,pack_catalog(raw))
        self.assertEqual(ready[78848:248000],image[78848:248000])
