"""Independent checks for the C prepared-cache CRC and bounded validator."""
import ctypes
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest
import zlib

ROOT = Path(__file__).resolve().parents[1]
SOURCES = ['amiga/src/alf_adf.c', 'amiga/src/alf_cache_checks.c']


@unittest.skipUnless(shutil.which('cc'), 'host C compiler unavailable')
class CacheChecksTests(unittest.TestCase):
    def test_crc_matches_zlib_for_all_tails_alignments_and_large_boundaries(self):
        with tempfile.TemporaryDirectory() as temporary:
            library = Path(temporary) / 'cache.so'
            subprocess.run(['cc', '-shared', '-fPIC', '-O2', '-std=c99', '-Wall', '-Wextra',
                '-Werror', '-pedantic', '-I', 'amiga/include', *SOURCES, '-o', str(library)],
                cwd=ROOT, check=True)
            crc = ctypes.CDLL(str(library)).alf_cache_crc32
            crc.argtypes = [ctypes.c_void_p, ctypes.c_size_t]
            crc.restype = ctypes.c_uint32
            self.assertEqual(crc(None, 0), 0)
            sizes = list(range(260)) + [511, 512, 513, 11264, 16384, 65535, 65536, 65537,
                262143, 262144, 262145, 303104, 303105, 524288]
            for size in sizes:
                data = bytes((i * 73 + (i >> 3)) & 255 for i in range(size))
                for alignment in range(4):
                    # No trailing readable bytes in this logical span are part
                    # of the CRC; sanitizer tests also instrument the C caller.
                    storage = ctypes.create_string_buffer(bytes(alignment) + data)
                    with self.subTest(size=size, alignment=alignment):
                        self.assertEqual(crc(ctypes.byref(storage, alignment), size), zlib.crc32(data))

    def test_old_validator_and_bitwise_crc_differential_with_sanitizers(self):
        with tempfile.TemporaryDirectory() as temporary:
            for mode in ('Os', 'O2', 'sanitized'):
                binary = Path(temporary) / mode
                extra = ['-fsanitize=address,undefined', '-fno-omit-frame-pointer'] if mode == 'sanitized' else []
                subprocess.run(['cc', '-O2' if mode == 'sanitized' else '-'+mode, *extra,
                    '-std=c99', '-Wall', '-Wextra', '-Werror', '-pedantic',
                    '-DALF_CACHE_CHECKS_TEST_MAIN', '-I', 'amiga/include', *SOURCES,
                    'amiga/tests/cache_checks_vectors.c', '-o', str(binary)], cwd=ROOT, check=True)
                subprocess.run([str(binary)], check=True)

    def test_persistent_cache_policy_and_interrupted_writes(self):
        with tempfile.TemporaryDirectory() as temporary:
            binary = Path(temporary) / 'cache-policy'
            subprocess.run(['cc', '-O2', '-fsanitize=address,undefined',
                '-fno-omit-frame-pointer', '-std=c99', '-Wall', '-Wextra', '-Werror',
                '-pedantic', '-I', 'amiga/include', *SOURCES,
                'amiga/src/alf_catalog_cache.c', 'amiga/src/alf_lz4.c', 'amiga/src/alf_cache_lz4.c', 'amiga/tests/test_catalog_cache.c',
                '-o', str(binary)], cwd=ROOT, check=True)
            subprocess.run([str(binary)], check=True)

    def test_committed_crc_tables_match_generator(self):
        subprocess.run([sys.executable, 'tools/generate_cache_crc_tables.py', '--check'],
                       cwd=ROOT, check=True)
