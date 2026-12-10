"""Compile and execute the runtime launcher's portable C payload core."""
from pathlib import Path
import ctypes
import zlib
import shutil
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]

@unittest.skipUnless(shutil.which('cc'), 'host C compiler unavailable')
class NativeTests(unittest.TestCase):
    def test_favourites_persistence_and_interrupted_writes(self):
        with tempfile.TemporaryDirectory() as temporary:
            binary = Path(temporary) / 'test_preferences'
            subprocess.run(['cc', '-O2', '-fsanitize=address,undefined',
                '-fno-omit-frame-pointer', '-std=c99', '-Wall', '-Wextra', '-Werror',
                '-pedantic', '-I', 'amiga/include', 'amiga/src/alf_adf.c',
                'amiga/src/alf_cache_checks.c', 'amiga/src/alf_preferences.c',
                'amiga/tests/test_preferences.c', '-o', str(binary)], cwd=ROOT, check=True)
            subprocess.run([str(binary)], check=True)

    def test_exclusive_timing_ledger_and_rollover(self):
        with tempfile.TemporaryDirectory() as temporary:
            binary = Path(temporary) / 'test_profile'
            subprocess.run(['cc', '-std=c99', '-Wall', '-Wextra', '-Werror',
                            '-pedantic', '-I', 'amiga/include', 'amiga/src/alf_profile.c',
                            'amiga/tests/test_profile.c', '-o', str(binary)],
                           cwd=ROOT, check=True, capture_output=True, text=True)
            subprocess.run([str(binary)], check=True)

    def test_optimized_parser_matches_frozen_reference(self):
        with tempfile.TemporaryDirectory() as temporary:
            binary = Path(temporary) / 'test_catalog_fast'
            subprocess.run(['cc', '-std=c99', '-Wall', '-Wextra', '-Werror',
                            '-pedantic', '-I', 'amiga/include', 'amiga/src/alf_catalog.c',
                            'amiga/tests/catalog_reference.c', 'amiga/tests/test_catalog_fast.c',
                            '-o', str(binary)], cwd=ROOT, check=True, capture_output=True, text=True)
            subprocess.run([str(binary)], check=True)

    def test_native_codec(self):
        with tempfile.TemporaryDirectory() as temporary:
            binary = Path(temporary) / 'test_da'
            subprocess.run(['cc', '-std=c99', '-Wall', '-Wextra', '-Werror',
                            '-pedantic', '-I', str(ROOT / 'amiga/include'),
                            str(ROOT / 'amiga/src/alf_da.c'),
                            str(ROOT / 'amiga/tests/test_da.c'), '-o', str(binary)],
                           check=True, capture_output=True, text=True)
            subprocess.run([str(binary)], check=True)

    def test_disk_crc_matches_catalog_generator(self):
        with tempfile.TemporaryDirectory() as temporary:
            library = Path(temporary) / 'adf_crc.so'
            subprocess.run(['cc', '-shared', '-fPIC', '-std=c99', '-Wall', '-Wextra', '-Werror',
                            '-I', str(ROOT / 'amiga/include'), str(ROOT / 'amiga/src/alf_adf.c'),
                            '-o', str(library)], check=True, capture_output=True, text=True)
            crc = ctypes.CDLL(str(library)).alf_adf_crc
            crc.argtypes = [ctypes.c_void_p, ctypes.c_size_t]
            crc.restype = ctypes.c_uint32
            for size in [0, 1, 7, 255, 512, 1024, 22 * 512, 16384]:
                data = bytes((i * 73 + (i >> 3)) & 255 for i in range(size))
                # Include odd input alignment; 68000 must never need word loads here.
                storage = ctypes.create_string_buffer(b'X' + data)
                with self.subTest(size=size):
                    self.assertEqual(crc(ctypes.byref(storage, 1), size), zlib.crc32(data))

    def test_direct_access_mfm_status(self):
        with tempfile.TemporaryDirectory() as temporary:
            binary = Path(temporary) / 'test_mfm'
            subprocess.run(['cc', '-std=c99', '-Wall', '-Wextra', '-Werror',
                            '-pedantic', '-I', 'amiga/include', 'amiga/src/alf_da.c',
                            'amiga/src/alf_mfm.c', 'amiga/src/alf_adf.c', 'amiga/tests/test_mfm.c', '-o', str(binary)],
                           cwd=ROOT, check=True, capture_output=True, text=True)
            subprocess.run([str(binary)], check=True)


    def test_usb_catalog_reads_fat32_and_parses_ordered_games(self):
        with tempfile.TemporaryDirectory() as temporary:
            binary = Path(temporary) / 'test_catalog'
            subprocess.run(['cc', '-std=c99', '-Wall', '-Wextra', '-Werror',
                            '-pedantic', '-DALF_PROFILE_ENABLED', '-I', 'amiga/include',
                            'amiga/src/alf_profile.c', 'amiga/src/alf_catalog.c',
                            'amiga/src/alf_fat32.c', 'amiga/tests/test_catalog.c', '-o', str(binary)],
                           cwd=ROOT, check=True, capture_output=True, text=True)
            subprocess.run([str(binary)], check=True)


@unittest.skipUnless(shutil.which('cc'), 'host C compiler unavailable')
class UiModelTests(unittest.TestCase):
    def test_ui_state_and_navigation(self):
        with tempfile.TemporaryDirectory() as temporary:
            binary = Path(temporary) / 'test_ui_model'
            subprocess.run(['cc', '-std=c99', '-Wall', '-Wextra', '-Werror', '-pedantic',
                            '-I', str(ROOT / 'amiga/ui'), str(ROOT / 'amiga/ui/model.c'),
                            str(ROOT / 'amiga/tests/test_ui_model.c'), '-o', str(binary)],
                           check=True, capture_output=True, text=True)
            subprocess.run([str(binary)], check=True)
