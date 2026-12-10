"""Compile and execute the runtime launcher's portable C payload core."""
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]

@unittest.skipUnless(shutil.which('cc'), 'host C compiler unavailable')
class NativeTests(unittest.TestCase):
    def test_native_codec(self):
        with tempfile.TemporaryDirectory() as temporary:
            binary = Path(temporary) / 'test_da'
            subprocess.run(['cc', '-std=c99', '-Wall', '-Wextra', '-Werror',
                            '-pedantic', '-I', str(ROOT / 'amiga/include'),
                            str(ROOT / 'amiga/src/alf_da.c'),
                            str(ROOT / 'amiga/tests/test_da.c'), '-o', str(binary)],
                           check=True, capture_output=True, text=True)
            subprocess.run([str(binary)], check=True)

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
                            '-pedantic', '-I', 'amiga/include', 'amiga/src/alf_catalog.c',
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
