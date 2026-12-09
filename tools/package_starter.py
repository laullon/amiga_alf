"""Package the ready-to-copy preview USB tree and its source/notices.

Inputs are reviewed game downloads in build/starter-inputs, a freshly built
ALFFAST.adf, and the known STM32F105 application update. Nothing is flashed.
The output separates optional firmware from files copied to the USB root.
"""
import argparse
import hashlib
import io
import json
from pathlib import Path
import subprocess
import tarfile
import tempfile
import zipfile

from build_ui import ROOT, checksum
from write_catalog import catalog_text

FF_REV = '830edcda740a1582d3dc76e0ee774b71ad400053'
FW_SHA = '85108b6354e8d650bd02310cba7ffcf38817291b906da471f12092044736aa83'
GAMES = [
    ('Solid Gold', 'SOLIDGLD', '81a08c1a73be2a5bc8e06f351572d3203d520293054ba833031268d6e7ffe0a6'),
    ('Trap Runner', 'TRAPRUN', '9fb4f4e78e44377ea340583f97feb986d87de751e015acf94b7edbd0e96aec91'),
]


def digest(data):
    return hashlib.sha256(data).hexdigest()


def package(upstream, output):
    inputs = ROOT / 'build/starter-inputs'
    firmware = (ROOT / 'build/boot-return/firmware/FF_Gotek-3.44-alf1.upd').read_bytes()
    if digest(firmware) != FW_SHA:
        raise ValueError('firmware differs from the verified STM32F105 application update')
    subprocess.run(['git', '-C', str(upstream), 'cat-file', '-e', FF_REV], check=True)
    files = {}
    def add(name, data):
        files[name] = data.encode() if isinstance(data, str) else data
    def copy(name, source):
        add(name, Path(source).read_bytes())

    # Build the catalog against the exact bytes that will be shipped. Temporary
    # absolute paths stay out of the shipped manifest and generated source.
    with tempfile.TemporaryDirectory() as temporary:
        directory = Path(temporary)
        records = []
        for title, short, expected in GAMES:
            data = (inputs / f'{short}.ADF').read_bytes()
            if len(data) != 901120 or checksum(data[:1024]) != 0xffffffff or digest(data) != expected:
                raise ValueError(f'game size, boot checksum or download hash mismatch: {short}')
            (directory / short).mkdir()
            (directory / short / f'{short}.ADF').write_bytes(data)
            add(f'USBROOT/ALF/{short}/{short}.ADF', data)
            records.append({'title': title, 'folder': short, 'image': f'{short}.ADF'})
        manifest = directory / 'catalog.json'
        manifest.write_text(json.dumps({'directory': str(directory), 'games': records}))
        add('USBROOT/ALFCAT.TXT', catalog_text(manifest))
        add('USBROOT/catalog.json', json.dumps({'directory': 'ALF', 'games': records}, indent=2) + '\n')

    launcher = (ROOT / 'build/ALFFAST.adf').read_bytes()
    if len(launcher) != 901120 or checksum(launcher[:1024]) != 0xffffffff:
        raise ValueError('launcher is not a valid DD boot image')
    copy('USBROOT/ALF/ALF.ADF', ROOT / 'build/ALFFAST.adf')
    add('USBROOT/INIT_A.CFG', 'ALF/ALF.ADF\n')
    add('USBROOT/FF.CFG', 'nav-mode = native\nimage-on-startup = static\nejected-on-startup = no\n'
        'folder-sort = always\nsort-priority = folders\nautoselect-file-secs = 2\nautoselect-folder-secs = 2\n')
    add('FIRMWARE/FF_Gotek-3.44-alf1.upd', firmware)
    copy('START-HERE.md', ROOT / 'docs/starter-pack.md')
    copy('NOTICES/ALF-GPL-3.0.txt', ROOT / 'LICENSE')
    copy('NOTICES/BOOTLOADER-UNLICENSE.txt', ROOT / 'amiga/boot/COPYING')
    copy('NOTICES/GCC-RUNTIME-EXCEPTION.txt', inputs / 'GCC-RUNTIME-EXCEPTION.txt')
    copy('NOTICES/SolidGold.readme', inputs / 'SolidGold.readme')
    copy('SOURCES/SolidGold_Source.lha', inputs / 'SolidGold_Source.lha')
    copy('NOTICES/TrapRunner-source-announcement.html', inputs / 'TrapRunner-source-announcement.html')
    copy('NOTICES/TrapRunner-download-page.html', inputs / 'TrapRunner-download-page.html')
    copy('NOTICES/GAME-PROVENANCE.md', ROOT / 'docs/starter-games.md')
    copy('NOTICES/FIRMWARE-PATCH-UNLICENSE.txt', ROOT / 'firmware/COPYING')

    # Export pristine tagged upstream source, applying only the shipped menu
    # patch. This avoids collecting local build products or unrelated changes.
    upstream_tar = subprocess.check_output(['git', '-C', str(upstream), 'archive', FF_REV])
    with tempfile.TemporaryDirectory() as temporary:
        directory = Path(temporary)
        with tarfile.open(fileobj=io.BytesIO(upstream_tar)) as archive:
            archive.extractall(directory, filter='data')
        subprocess.run(['git', 'apply', str(ROOT / 'firmware/flashfloppy-v3.44-load-startup.patch')],
                       cwd=directory, check=True)
        copy('NOTICES/FLASHFLOPPY-COPYING.txt', directory / 'COPYING')
        buffer = io.BytesIO()
        with tarfile.open(fileobj=buffer, mode='w:gz') as archive:
            for path in sorted(directory.rglob('*')):
                if path.is_file():
                    archive.add(path, arcname='flashfloppy-3.44-alf1/' + str(path.relative_to(directory)))
        add('SOURCES/flashfloppy-3.44-alf1.tar.gz', buffer.getvalue())

    # Include the exact project files from this checkout, excluding Git internals,
    # ROMs, downloaded binaries and private/ignored working files.
    names = subprocess.check_output(['git', 'ls-files', '-z'], cwd=ROOT).decode().split('\0')
    buffer = io.BytesIO()
    with tarfile.open(fileobj=buffer, mode='w:gz') as archive:
        for name in sorted(filter(None, names)):
            archive.add(ROOT / name, arcname='amiga_alf/' + name)
    add('SOURCES/amiga_alf-source.tar.gz', buffer.getvalue())
    revision = subprocess.check_output(['git', 'rev-parse', 'HEAD'], cwd=ROOT, text=True).strip()
    add('BUILD-INFO.json', json.dumps({'preview': 'starter-preview-1', 'alf_revision': revision,
        'flashfloppy_revision': FF_REV, 'firmware_target': 'STM32F105/Shugart',
        'launcher_sha256': digest(launcher), 'firmware_sha256': digest(firmware),
        'catalog': 'ALFCAT.TXT/ALF2', 'hardware_retest': 'pending for latest launcher changes'}, indent=2) + '\n')
    add('SHA256SUMS.txt', ''.join(f'{digest(data)}  {name}\n' for name, data in sorted(files.items())))
    output.parent.mkdir(parents=True, exist_ok=True)
    with zipfile.ZipFile(output, 'w', compression=zipfile.ZIP_DEFLATED) as archive:
        for name, data in sorted(files.items()):
            archive.writestr(name, data)
    # Reopen the deliverable and verify every archived member against its hash.
    with zipfile.ZipFile(output) as archive:
        assert archive.testzip() is None
        for name, data in files.items():
            assert digest(archive.read(name)) == digest(data), name
    print(json.dumps({'zip': str(output), 'bytes': output.stat().st_size,
                      'sha256': digest(output.read_bytes()), 'files': len(files)}, indent=2))


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--flashfloppy-source', type=Path, required=True)
    parser.add_argument('--output', type=Path, default=ROOT / 'build/releases/ALF-starter-preview-1.zip')
    args = parser.parse_args()
    package(args.flashfloppy_source.resolve(), args.output.resolve())
