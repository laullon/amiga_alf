"""Inventory a filename-tagged ADF collection and plan a normal A.L.F. library.

Planning is read-only. Source names and all exclusions stay in a private JSON
report. Disk groups require explicit Disk N of M tags and matching release
metadata; alternate cracks are ranked deterministically, never scraped online.
"""
import argparse
from collections import defaultdict
import hashlib
import json
import os
import tempfile
from pathlib import Path
import re
import shutil
import unicodedata
import zlib
from build_ui import checksum, USB_CATALOG_GAMES
from library_names import readable_disk_names, valid_disk_name, boot_key

DISK = re.compile(r'\(Disk\s+(\d+)\s+of\s+(\d+)\)', re.I)
PARENS = re.compile(r'\(([^()]*)\)')
ADF_BYTES = 901120


def ascii_title(title):
    value = unicodedata.normalize('NFKD', title).encode('ascii', 'ignore').decode()
    return re.sub(r'\s+', ' ', value.replace('|', ' ')).strip()


def describe(path, source):
    """Use explicit filename fields, keeping hardware/language tags distinct."""
    stem = path.stem
    title = re.split(r'\s*\(', stem, maxsplit=1)[0].strip()
    match = DISK.search(stem)
    number, total = (int(match[1]), int(match[2])) if match else (1, 1)
    fields = []
    for field in PARENS.finditer(stem):
        part = field[1]
        if DISK.fullmatch(field[0]):
            continue
        # Ignore only an adjacent matching disk letter, never language tags.
        if match and 1 <= number <= 26 and field.start() == match.end() and part.upper() == chr(64 + number):
            continue
        fields.append(part)
    year = next((part[:4] for part in fields if re.match(r'^\d{4}(?:$|-)', part)), '')
    return {'source': str(path.relative_to(source)), 'title': title, 'year': year,
            'number': number, 'total': total, 'release': [part.casefold() for part in fields]}


def rank(row, boot=None):
    name = row['source'].casefold()
    # Prefer ordinary releases over known bad/overdump/hack alternatives.
    penalty = sum(weight for code, weight in [('b', 100), ('o', 60), ('h', 20),
                  ('t', 10), ('a', 5)]
                  if re.search(r'\[' + code + r'(?:[0-9]+)?(?: [^\]]*)?\]', name))
    cracker = re.search(r'\[cr ([^\]]+)\]', name)
    preferred = re.search(r'\[cr ([^\]]+)\]', boot['source'].casefold()) if boot else None
    if preferred and cracker and preferred[1] != cracker[1]:
        penalty += 30
    return penalty, len(name), name


def plan_library(source, destination):
    source, destination = source.resolve(), destination.resolve()
    if not source.is_dir():
        raise ValueError('source library directory does not exist')
    groups, excluded = defaultdict(list), []
    files = sorted((p for p in source.rglob('*') if p.is_file()
                    and not p.name.startswith('.') and p.suffix.lower() == '.adf'),
                   key=lambda p: str(p).casefold())
    for index, path in enumerate(files):
        row = describe(path, source)
        size = path.stat().st_size
        if size != ADF_BYTES:
            excluded.append({'source': row['source'], 'reason': 'not a standard 880 KiB ADF', 'bytes': size})
            continue
        with path.open('rb') as image:
            cylinder = image.read(22 * 512)
        row['bootable'] = len(cylinder) == 22 * 512 and checksum(cylinder[:1024]) == 0xffffffff
        row['cylinder_crc'] = zlib.crc32(cylinder)
        row['bytes'] = size
        groups[row['title'].casefold()].append(row)
        if index % 1000 == 0:
            print(f'Inspected {index + 1}/{len(files)} ADFs', flush=True)
    selected, unavailable, used_names = [], [], set()
    for title_key, rows in sorted(groups.items()):
        releases = defaultdict(list)
        for row in rows:
            releases[(tuple(row['release']), row['total'])].append(row)
        candidates = []
        for (_, total), release in releases.items():
            if not 1 <= total <= 99:
                continue
            positions = {n: [r for r in release if r['number'] == n] for n in range(1, total + 1)}
            boots = [r for r in positions[1] if r['bootable']]
            if not boots or not all(positions.values()):
                continue
            boot = min(boots, key=rank)
            disks = [boot] + [min(positions[n], key=lambda r: rank(r, boot)) for n in range(2, total + 1)]
            candidates.append(disks)
        if not candidates:
            unavailable.append({'title': rows[0]['title'], 'reason': 'no complete set with a checksum-valid first disk',
                                'sources': [r['source'] for r in rows]})
            continue
        disks = min(candidates, key=lambda group: rank(group[0]))
        title = ascii_title(disks[0]['title'])
        prefix = re.sub('[^A-Z0-9]', '', title.upper())[:4].ljust(4, '_')
        suffix = hashlib.sha256(title_key.encode()).hexdigest()[:4].upper()
        folder = prefix + suffix
        if folder in used_names:
            raise ValueError(f'folder-name collision for {title}; plan needs a different alias')
        used_names.add(folder)
        selected.append({'title': title[:23], 'source_title': disks[0]['title'], 'folder': folder,
                         'year': disks[0]['year'], 'disks': readable_disk_names(disks[0]['title'], len(disks)),
                         'boot_key': 'D01.ADF',
                         'sources': disks, 'alternatives': [r['source'] for r in rows if r not in disks]})
    disk_count = sum(len(game['sources']) for game in selected)
    report = {'source': str(source), 'destination': str(destination), 'adf_files_scanned': len(files),
              'titles_scanned': len(groups), 'games_selected': len(selected), 'disks_selected': disk_count,
              'copy_bytes': disk_count * ADF_BYTES, 'free_bytes': shutil.disk_usage(destination.parent).free,
              'games': selected, 'unsupported_files': excluded, 'unavailable_titles': unavailable,
              'grouping': 'Explicit disk numbers and matching parenthesized release metadata; hardware compatibility unverified.'}
    return report


def manifest(report):
    return {'directory': report['destination'], 'games': [
        {key: game[key] for key in ['title', 'folder', 'year', 'disks', 'boot_key'] if key in game} for game in report['games']]}


def source_path(report, relative):
    root = Path(report['source']).resolve()
    path = (root / relative).resolve()
    if not path.is_relative_to(root) or not path.is_file():
        raise ValueError(f'game source is outside the library or missing: {relative}')
    return path


def validate_plan(report):
    """Reject edited/incomplete plans before creating destination files."""
    games = report.get('games')
    if not isinstance(games, list) or not 1 <= len(games) <= USB_CATALOG_GAMES:
        raise ValueError(f'plan must contain 1 to {USB_CATALOG_GAMES} games')
    folders = set()
    for game in games:
        folder = game['folder']
        if not re.fullmatch(r'[A-Z0-9_]{8}', folder) or folder in folders:
            raise ValueError('invalid or duplicate planned game folder')
        folders.add(folder)
        names, sources = game['disks'], game['sources']
        if not 1 <= len(names) <= 99 or len(names) != len(sources) or len({n.casefold() for n in names}) != len(names):
            raise ValueError('planned disk names and source counts differ')
        boot_key(game, names)
        if names != sorted(names, key=str.casefold):
            raise ValueError('planned disks must be in filename order')
        for name, row in zip(names, sources):
            if not valid_disk_name(name) or row['bytes'] != ADF_BYTES:
                raise ValueError('invalid planned disk name or size')
            source_path(report, row['source'])


def stage_library(report, destination):
    """Prepare private host aliases for validation; never copy game content."""
    validate_plan(report)
    destination.mkdir(parents=True, exist_ok=True)
    for game in report['games']:
        folder = destination / game['folder']
        folder.mkdir(exist_ok=True)
        for name, row in zip(game['disks'], game['sources']):
            target = source_path(report, row['source'])
            alias = folder / name
            if alias.is_symlink() and alias.resolve() == target:
                continue
            if alias.exists() or alias.is_symlink():
                raise ValueError(f'staging alias already exists: {alias}')
            alias.symlink_to(target)
    data = manifest(report)
    data['directory'] = str(destination.resolve())
    return data


def file_hash(path):
    digest = hashlib.sha256()
    with path.open('rb') as file:
        for block in iter(lambda: file.read(1024 * 1024), b''):
            digest.update(block)
    return digest.hexdigest()


def deduplicate_aliases(report):
    """Merge only complete disk sets with identical ordered SHA-256 hashes.

    Boot-cylinder collisions alone are not duplicate content. Alias titles
    remain in the private report; no source file is removed or changed.
    """
    if report.get('aliases_checked'): return
    groups = defaultdict(list)
    for game in report['games']:
        groups[game['sources'][0]['cylinder_crc']].append(game)
    aliases, omitted, checked = [], set(), 0
    for group in groups.values():
        if len(group) < 2: continue
        seen = {}
        for game in group:
            signature = tuple(file_hash(source_path(report, row['source'])) for row in game['sources'])
            if signature in seen:
                aliases.append({'title':game['source_title'], 'canonical_title':seen[signature]['source_title'],
                                'canonical_folder':seen[signature]['folder'], 'sources':game['sources']})
                omitted.add(game['folder'])
            else:
                seen[signature] = game
            checked += 1
            if checked % 25 == 0: print(f'Checked {checked} shared-cylinder entries for exact content aliases', flush=True)
    report['games'] = [game for game in report['games'] if game['folder'] not in omitted]
    report['content_aliases'] = aliases
    report['aliases_checked'] = True
    report['games_selected'] = len(report['games'])
    report['disks_selected'] = sum(len(game['sources']) for game in report['games'])
    report['copy_bytes'] = report['disks_selected'] * ADF_BYTES
    print(f'Merged {len(aliases)} exact disk-set aliases; all originals retained', flush=True)


def discard_appledouble(path):
    """Remove a new copy's macOS-only sidecar, never the ADF content.

    On FAT, provenance attributes can consume a whole cluster for each file
    and folder. Only call this for destinations created by this importer.
    Validate the AppleDouble header so a similarly named data file survives.
    """
    sidecar = path.with_name('._' + path.name)
    if sidecar.is_file():
        with sidecar.open('rb') as file:
            header = file.read(8)
        if header == b'\x00\x05\x16\x07\x00\x02\x00\x00':
            sidecar.unlink()
            return True
    return False


def copy_library(report, journal):
    """Copy verified disks into new folders. Originals are never renamed.

    Check FAT allocation overhead, not just file sizes. A partial run can be
    resumed: existing destinations must match their sources byte for byte.
    Only the temporary file created by this invocation may be removed.
    """
    validate_plan(report)
    destination = Path(report['destination']).resolve()
    if not destination.parent.is_dir():
        raise ValueError('destination parent must exist')
    unit = os.statvfs(destination.parent).f_frsize
    needed = 0
    for game in report['games']:
        if not re.fullmatch(r'[A-Z0-9_]{8}', game['folder']):
            raise ValueError('invalid planned folder name')
        folder = destination / game['folder']
        if not folder.exists():
            entries = 2 + sum(1 + (len(n) + 12) // 13 for n in game['disks'])
            needed += ((entries * 32 + unit - 1) // unit) * unit
        for name, row in zip(game['disks'], game['sources']):
            if not valid_disk_name(name):
                raise ValueError('invalid planned disk name')
            source_path(report, row['source'])
            if not (folder / name).exists():
                needed += ((row['bytes'] + unit - 1) // unit) * unit
    # Root directory entries also consume clusters once there are thousands
    # of game folders. Count its final size conservatively on resumed copies.
    needed += ((len(report['games']) + 3) * 32 + unit - 1) // unit * unit
    free = shutil.disk_usage(destination.parent).free
    if free < needed + 32 * 1024 * 1024:
        raise ValueError(f'not enough space: {needed} allocated bytes plus 32 MiB reserve, {free} free')
    print(f'Copy allocation: {needed} bytes; free: {free}; originals retained', flush=True)
    new_destination = not destination.exists()
    destination.mkdir(exist_ok=True)
    if new_destination: discard_appledouble(destination)
    copied = 0
    with journal.open('a') as log:
        for game in report['games']:
            folder = destination / game['folder']
            new_folder = not folder.exists()
            folder.mkdir(exist_ok=True)
            if new_folder: discard_appledouble(folder)
            if folder.is_symlink(): raise ValueError('destination folder must not be a symlink')
            allowed = set(game['disks'])
            unexpected = [p.name for p in folder.iterdir() if not p.name.startswith('.') and p.name not in allowed]
            if unexpected: raise ValueError(f'unexpected files in {folder}: {unexpected}')
            for name, row in zip(game['disks'], game['sources']):
                source = source_path(report, row['source'])
                target = folder / name
                with source.open('rb') as image:
                    head = image.read(22 * 512)
                if source.stat().st_size != row['bytes'] or zlib.crc32(head) != row['cylinder_crc']:
                    raise ValueError(f'source changed since planning: {source}')
                if target.is_symlink(): raise ValueError('destination file must not be a symlink')
                if target.exists():
                    digest = file_hash(source)
                    if file_hash(target) != digest: raise ValueError(f'existing file differs: {target}')
                else:
                    temporary = None
                    try:
                        digest = hashlib.sha256()
                        with source.open('rb') as image, tempfile.NamedTemporaryFile(
                                prefix='.ALF-', dir=folder, delete=False) as output:
                            temporary = Path(output.name)
                            for block in iter(lambda: image.read(1024 * 1024), b''):
                                digest.update(block)
                                output.write(block)
                            # Flush to the filesystem for byte verification. A device
                            # flush per 880 KiB file overwhelms some USB sticks; safe
                            # eject commits queued writes after the complete setup.
                            output.flush()
                        digest = digest.hexdigest()
                        if temporary.stat().st_size != row['bytes'] or file_hash(temporary) != digest:
                            raise ValueError(f'copy verification failed: {target}')
                        os.replace(temporary, target)
                        temporary = None
                        discard_appledouble(target)
                    finally:
                        if temporary is not None: temporary.unlink(missing_ok=True)
                log.write(json.dumps({'source':str(source), 'destination':str(target), 'sha256':digest}) + '\n')
                log.flush()
                copied += 1
                if copied % 50 == 0: print(f'Copied and verified {copied}/{report["disks_selected"]} disks', flush=True)
        os.fsync(log.fileno())
    print(f'Copied and verified {copied} disks; original library unchanged', flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('source', type=Path)
    parser.add_argument('destination', type=Path)
    parser.add_argument('--report', type=Path, required=True)
    parser.add_argument('--apply-plan', action='store_true', help='reuse this report instead of scanning again')
    parser.add_argument('--stage', type=Path, help='create private host aliases for catalog validation')
    parser.add_argument('--copy', action='store_true', help='copy games into the destination, preserving originals')
    args = parser.parse_args()
    try:
        if args.apply_plan:
            report = json.loads(args.report.read_text())
            if report['source'] != str(args.source.resolve()) or report['destination'] != str(args.destination.resolve()):
                raise ValueError('source/destination differ from the saved plan')
        else:
            report = plan_library(args.source, args.destination)
        deduplicate_aliases(report)
        args.report.parent.mkdir(parents=True, exist_ok=True)
        args.report.write_text(json.dumps(report, indent=2) + '\n')
        args.report.with_suffix('.manifest.json').write_text(json.dumps(manifest(report), indent=2) + '\n')
        if args.stage:
            staged = stage_library(report, args.stage)
            args.report.with_suffix('.staged.json').write_text(json.dumps(staged, indent=2) + '\n')
        if args.copy:
            copy_library(report, args.report.with_suffix('.copy.jsonl'))
        print(json.dumps({key: value for key, value in report.items()
                          if key not in ['games', 'unsupported_files', 'unavailable_titles', 'content_aliases']}, indent=2))
        print(f"Unsupported images: {len(report['unsupported_files'])}; unavailable titles: {len(report['unavailable_titles'])}")
    except (OSError, ValueError) as error:
        parser.exit(1, f'import-library: {error}\n')


if __name__ == '__main__':
    main()
