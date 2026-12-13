"""Compare desktop prefill against production C parsing AND cache loading."""
import ctypes
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).parents[1] / 'tools'))
import build_ui
import packed_catalog
import prepare_adf
from adf_cache_fixture import DESCRIPTOR0, DESCRIPTOR1, OFFSET, RECORD
from adf_cache_format import image_records
from test_ui_build import executable

ROOT = Path(__file__).parents[1]


class Game(ctypes.Structure):
    _fields_ = [('title', ctypes.c_char*24), ('folder', ctypes.c_char*9), ('image', ctypes.c_char*13),
                ('crc', ctypes.c_uint32), ('sample_crc', ctypes.c_uint32), ('sample_sector', ctypes.c_uint16),
                ('disks', ctypes.c_uint8), ('genre', ctypes.c_char*10), ('year', ctypes.c_char*5),
                ('category', ctypes.c_uint8), ('favourite', ctypes.c_uint8)]


def serialize(g):
    return RECORD.pack(g.title, g.folder, g.image, g.crc, g.sample_crc, g.sample_sector,
                       g.disks, g.genre, g.year, g.category, g.favourite)


class PrepareADFTests(unittest.TestCase):
    def test_prefill_is_bounded_and_preserves_program_and_preferences(self):
        original = bytearray(build_ui.disk_image(bytes(4), executable()))
        original[78848:78853] = b'FAVS!'
        raw = b'ALF3\nTitle|GAME|D01.ADF|2|1234abcd|22|87654321|ACTION||1\n'
        image, report = prepare_adf.prepare(original, packed_catalog.pack_catalog(raw))
        self.assertEqual(report['games'], 1)
        self.assertEqual(image[78848:78853], b'FAVS!')
        self.assertEqual(image[:DESCRIPTOR0], original[:DESCRIPTOR0])
        self.assertEqual(image[DESCRIPTOR1:DESCRIPTOR1+512], bytes(512))
        self.assertEqual(RECORD.unpack_from(image_records(image))[8], b'-'+bytes(4))
        allowed = [(DESCRIPTOR0,DESCRIPTOR0+512), (DESCRIPTOR1,DESCRIPTOR1+512),
                   (OFFSET,OFFSET+303104), (OFFSET+304128,OFFSET+304128+303104)]
        self.assertTrue(all(any(start <= i < end for start,end in allowed)
                            for i,(a,b) in enumerate(zip(original,image)) if a != b))
        corrupt = bytearray(packed_catalog.pack_catalog(raw)); corrupt[-1] ^= 1
        with self.assertRaises(ValueError):
            prepare_adf.prepare(original, corrupt)
        original[16:20] = (70000).to_bytes(4, 'big')
        with self.assertRaisesRegex(ValueError, 'valid ALF'):
            prepare_adf.prepare(original, packed_catalog.pack_catalog(raw))
        # A checksum-valid historical image may still occupy cache tracks.
        # Exercise the overlap guard itself, not only the checksum guard.
        original[4:8] = bytes(4)
        original[4:8] = (build_ui.checksum(original[:1024]) ^ 0xffffffff).to_bytes(4, 'big')
        with self.assertRaisesRegex(ValueError, 'overlaps'):
            prepare_adf.prepare(original, packed_catalog.pack_catalog(raw))

    def test_program_upgrade_copies_only_reserved_preferences(self):
        base=build_ui.disk_image(bytes(4),executable())
        donor=bytearray(base);donor[78848:78853]=b'STARS';donor[236544:236549]=b'ROOT!'
        donor[OFFSET:OFFSET+5]=b'CACHE'
        changed=prepare_adf.with_preferences(base,donor)
        self.assertEqual(changed[:DESCRIPTOR0],base[:DESCRIPTOR0])
        self.assertEqual(changed[OFFSET:],base[OFFSET:])
        self.assertEqual(changed[78848:78853],b'STARS')
        self.assertEqual(changed[236544:236549],b'ROOT!')
        with self.assertRaises(ValueError):prepare_adf.with_preferences(base,bytes(901120))

    @unittest.skipUnless(shutil.which('cc'), 'host C compiler unavailable')
    def test_prefill_matches_production_parser_and_loader(self):
        # Distinct fields, absent year/folder, categories, favourites and 4096
        # records exercise serialization boundaries without an emulator boot.
        lines = ['ALF3']
        for i in range(4096):
            lines.append(f'Game {i}|G{i:07d}|D01.ADF|{1+i%99}|{i*7919:08x}|{22+i%1738}|'
                         f'{i*104729:08x}|{("ACTION","RACING","PUZZLE")[i%3]}|'
                         f'{"1991" if i%2 else ""}|{i%2}')
        raw = ('\n'.join(lines)+'\n').encode()
        with tempfile.TemporaryDirectory() as name:
            library = Path(name) / 'cache.so'
            # The adapter exposes the production cache loader with a read-only
            # byte image. Host struct padding is intentionally NOT serialized.
            adapter = Path(name) / 'adapter.c'
            adapter.write_text('''#include "alf_catalog_cache.h"
#include <string.h>
#include <stdlib.h>
static void release(void *p,size_t n) { (void)n;free(p); }
static int rd(void *ctx,uint32_t offset,void *out,size_t n) {
 if(offset>901120 || n>901120-offset)return -1;
 memcpy(out,(const unsigned char *)ctx+offset,n);return 0;
}
int load_image(void *image,struct alf_catalog_game *games) {
 struct alf_cache_io io={0};struct alf_cache_descriptor d[2];
 io.context=image;io.read=rd;io.allocate=malloc;io.release=release;
 if(alf_cache_scan(&io,d)||!d[0].valid)return -1;
 return alf_cache_load(&io,&d[0],games,4096);
}
''')
            subprocess.run(['cc','-shared','-fPIC','-O2','-Wall','-Wextra','-Werror',
                '-I','amiga/include','amiga/src/alf_catalog.c','amiga/src/alf_fat32.c',
                'amiga/src/alf_adf.c','amiga/src/alf_cache_checks.c',
                'amiga/src/alf_catalog_cache.c','amiga/src/alf_lz4.c','amiga/src/alf_cache_lz4.c',str(adapter),'-o',str(library)], cwd=ROOT, check=True)
            api = ctypes.CDLL(str(library))
            api.alf_catalog_parse.argtypes = [ctypes.c_char_p,ctypes.c_size_t,ctypes.POINTER(Game),ctypes.c_size_t]
            expected = (Game*4096)()
            self.assertEqual(api.alf_catalog_parse(raw,len(raw),expected,4096),4096)
            records = prepare_adf.records_from_text(raw)
            self.assertEqual(records,b''.join(map(serialize,expected)))
            image,_ = prepare_adf.prepare(build_ui.disk_image(bytes(4),executable()),
                                          packed_catalog.pack_catalog(raw))
            api.load_image.argtypes = [ctypes.c_void_p,ctypes.POINTER(Game)]
            actual = (Game*4096)()
            self.assertEqual(api.load_image(ctypes.create_string_buffer(image),actual),0)
            self.assertEqual(records,b''.join(map(serialize,actual)))
            # A literal block inside an otherwise compressed bank shares the
            # same directory contract. Exercise its copy path across records.
            from adf_cache_format import descriptor, DESCRIPTOR0, OFFSET, STRIDE
            from packed_catalog import BLOCK, compress_block
            body=bytearray();lengths=[]
            for at in range(0,len(records),BLOCK):
                block=records[at:at+BLOCK]
                encoded=block if at==0 else compress_block(block)
                if len(encoded)>=len(block):encoded=block
                lengths.append(len(encoded));body.extend(encoded)
                body.extend(bytes((-len(encoded))%512))
            mixed=bytearray(image)
            mixed[OFFSET:OFFSET+len(body)]=body
            mixed[DESCRIPTOR0:DESCRIPTOR0+512]=descriptor(0,4096,1,image[DESCRIPTOR0+24:DESCRIPTOR0+56],lengths)
            self.assertEqual(api.load_image(ctypes.create_string_buffer(bytes(mixed)),actual),0)
            self.assertEqual(records,b''.join(map(serialize,actual)))
