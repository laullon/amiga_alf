"""Independent decoder checks and sanitized compressed-cache policy tests."""
import ctypes
from pathlib import Path
import random
import shutil
import subprocess
import sys
import tempfile
import unittest
sys.path.insert(0,str(Path(__file__).parents[1]/'tools'))
from packed_catalog import decompress_block
from adf_cache_format import descriptor,decode_descriptor,pack_records,RECORD
from adf_cache_fixture import prepared_records
ROOT=Path(__file__).parents[1]


class CacheDirectoryTests(unittest.TestCase):
    def test_packed_directory_and_raw_fallback(self):
        records=prepared_records(8);body,lengths=pack_records(records)
        self.assertTrue(lengths);self.assertLess(len(body),1024)
        info=decode_descriptor(descriptor(0,8,1,bytes([1])*32,lengths),0)
        self.assertEqual(info['stored'],len(body))
        tiny=prepared_records(1);body,lengths=pack_records(tiny)
        self.assertEqual(len(body),512);self.assertFalse(lengths)
        with self.assertRaises(ValueError):descriptor(0,8,1,bytes([1])*32,[0])


@unittest.skipUnless(shutil.which('cc'),'host C compiler unavailable')
class CompressedCacheTests(unittest.TestCase):
    def test_native_encoder_with_independent_python_decoder(self):
        with tempfile.TemporaryDirectory() as name:
            lib=Path(name)/'encoder.so'
            subprocess.run(['cc','-shared','-fPIC','-O2','-Wall','-Wextra','-Werror','-I','amiga/include',
                'amiga/src/alf_cache_lz4.c','-o',str(lib)],cwd=ROOT,check=True)
            encode=ctypes.CDLL(str(lib)).alf_cache_lz4_encode
            encode.argtypes=[ctypes.c_void_p,ctypes.c_size_t,ctypes.c_void_p,ctypes.c_size_t,ctypes.c_void_p]
            encode.restype=ctypes.c_int
            rng=random.Random(301)
            cases=[bytes(rng.randrange(256) for _ in range(n)) for n in (1,4,11,12,15,16,255,256,512,16384)]
            cases += [bytes(16384),b'ABCD'*4096,prepared_records(8)]
            full=prepared_records()
            cases += [full[i:i+16384] for i in range(0,len(full),16384)]
            for raw in cases:
                output=ctypes.create_string_buffer(16464);table=(ctypes.c_uint16*4096)()
                n=encode(ctypes.create_string_buffer(raw),len(raw),output,16464,table)
                self.assertGreater(n,0);self.assertEqual(decompress_block(output.raw[:n],len(raw)),raw)
                self.assertEqual(encode(ctypes.create_string_buffer(raw),len(raw),output,0,table),-1)

    def test_journal_recovery_and_bounds_with_sanitizers(self):
        with tempfile.TemporaryDirectory() as name:
            binary=Path(name)/'policy'
            subprocess.run(['cc','-O2','-fsanitize=address,undefined','-fno-omit-frame-pointer',
                '-std=c99','-Wall','-Wextra','-Werror','-pedantic','-I','amiga/include',
                'amiga/src/alf_adf.c','amiga/src/alf_cache_checks.c','amiga/src/alf_lz4.c',
                'amiga/src/alf_cache_lz4.c','amiga/src/alf_catalog_cache.c',
                'amiga/tests/test_compressed_cache.c','-o',str(binary)],cwd=ROOT,check=True)
            subprocess.run([str(binary)],check=True)
