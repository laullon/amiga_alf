"""Plan/apply reversible filename-only changes to an installed ALF library.

Read full titles from an existing import report. Never open its original source
collection for writing. The saved plan plus a local SHA-256 journal supports
resume and rollback, including interruption between rename and completion log.
"""
import argparse
import copy
import hashlib
import json
import os
from pathlib import Path
import re
from import_library import file_hash
from library_names import boot_key, readable_disk_names, valid_disk_name
from build_ui import selectable_entries


def plan_names(report, manifest):
    root = Path(manifest['directory']).resolve()
    if root != Path(report['destination']).resolve():
        raise ValueError('manifest and import destination differ')
    titles = {game['folder']: game['source_title'] for game in report['games']}
    updated, changes = copy.deepcopy(manifest), []
    for game in updated['games']:
        old = game.get('disks', [game.get('image')])
        names = readable_disk_names(titles[game['folder']], len(old))
        key = boot_key(game, old)
        game.pop('image', None)
        game.update(disks=names, boot_key=key)
        changes.extend({'folder': game['folder'], 'old': before, 'new': after}
                       for before, after in zip(old, names) if before != after)
    plan = {'version': 1, 'directory': str(root), 'changes': changes,
            'before': manifest, 'after': updated}
    preflight(plan, {})
    return plan


def plan_id(plan):
    return hashlib.sha256(json.dumps(plan, sort_keys=True).encode()).hexdigest()


def journal_entries(path, identifier):
    """An incomplete final log line is harmless: intent was synced first."""
    entries = {}
    if path.exists():
        lines = path.read_text().splitlines()
        for index, line in enumerate(lines):
            try:
                row = json.loads(line)
            except json.JSONDecodeError:
                if index == len(lines)-1:
                    break
                raise ValueError('damaged rename journal') from None
            if row['plan_id'] != identifier:
                raise ValueError('rename journal belongs to another plan')
            entries[(row['folder'], row['old'])] = row
    return entries


def preflight(plan, entries, rollback=False):
    """Validate the entire operation before its first rename; never overwrite."""
    if plan.get('version') != 1:
        raise ValueError('unsupported rename plan')
    root = Path(plan['directory'])
    if root.is_symlink() or not root.is_dir():
        raise ValueError('installed library must be a real directory')
    seen, by_folder = set(), {}
    for change in plan['changes']:
        folder, old, new = (change[k] for k in ('folder', 'old', 'new'))
        if not re.fullmatch(r'[A-Z0-9_]{1,8}', folder) or not all(map(valid_disk_name, (old, new))):
            raise ValueError('unsafe rename path')
        parent = root / folder
        if parent.is_symlink() or not parent.is_dir():
            raise ValueError(f'game folder missing or linked: {folder}')
        for name in (old, new):
            key = (folder, name.casefold())
            if key in seen:
                raise ValueError('duplicate or case-colliding rename path')
            seen.add(key)
        before, after = parent / old, parent / new
        # Exactly one side must exist, even on a resumed or reversed operation.
        if before.exists() == after.exists() or before.is_symlink() or after.is_symlink():
            raise ValueError(f'rename has missing or conflicting paths: {folder}/{old}')
        present = before if before.exists() else after
        if not present.is_file() or present.stat().st_size != 901120:
            raise ValueError(f'not a standard ADF: {present}')
        record = entries.get((folder, old))
        if (after.exists() or rollback) and record is None:
            raise ValueError('renamed file has no saved SHA-256 intent')
        by_folder.setdefault(folder, set()).add(present.name)
    # A partially migrated set may already have the desired name on some
    # disks. They remain part of the exact selectable set, without a rename.
    changed = {(c['folder'], c['old']) for c in plan['changes']}
    for game in plan['before']['games']:
        folder = game['folder']
        if folder in by_folder:
            for name in game.get('disks', [game.get('image')]):
                if not valid_disk_name(name):
                    raise ValueError('unsafe unchanged filename')
                if (folder, name) not in changed:
                    by_folder[folder].add(name)
    for folder, expected in by_folder.items():
        if selectable_entries(root / folder) != expected:
            raise ValueError(f'unlisted selectable files in game folder: {folder}')


def apply_names(plan, journal, rollback=False):
    """Hash current game bytes, sync intent, then rename in the same folder.

    This preserves game saves made since import. A resumed rename must match
    its recorded hash. No original ADF is copied, deleted or overwritten.
    """
    identifier = plan_id(plan)
    entries = journal_entries(journal, identifier)
    preflight(plan, entries, rollback)
    journal.parent.mkdir(parents=True, exist_ok=True)
    # Remove only a torn final JSON fragment before appending recovery records.
    if journal.exists():
        data = journal.read_bytes()
        if data and not data.endswith(b'\n'):
            with journal.open('r+b') as log:
                log.truncate(data.rfind(b'\n')+1)
    count = 0
    with journal.open('a') as log:
        for change in plan['changes']:
            parent = Path(plan['directory']) / change['folder']
            before, after = parent / change['old'], parent / change['new']
            source, target = (after, before) if rollback else (before, after)
            present = source if source.exists() else target
            record = entries.get((change['folder'], change['old']))
            digest = file_hash(present)
            if record and record['sha256'] != digest:
                raise ValueError(f'file changed since rename intent: {present}')
            row = {**change, 'plan_id': identifier, 'sha256': digest,
                   'direction': 'rollback' if rollback else 'forward', 'state': 'intent'}
            log.write(json.dumps(row) + '\n')
            log.flush()
            os.fsync(log.fileno())
            if source.exists():
                if target.exists():
                    raise ValueError(f'refusing to overwrite: {target}')
                stat = source.stat()
                source.rename(target)
                now = target.stat()
                if (stat.st_size, stat.st_mtime_ns) != (now.st_size, now.st_mtime_ns):
                    raise ValueError(f'file metadata changed during rename: {target}')
            row['state'] = 'done'
            log.write(json.dumps(row) + '\n')
            log.flush()
            count += 1
            if count % 100 == 0:
                print(f'Renamed/verified {count}/{len(plan["changes"])} disks', flush=True)
        os.fsync(log.fileno())
    return plan['before' if rollback else 'after']


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('plan', type=Path)
    parser.add_argument('--report', type=Path, help='create a read-only plan from this import report')
    parser.add_argument('--manifest', type=Path, help='input manifest when planning, output after apply')
    parser.add_argument('--apply', action='store_true')
    parser.add_argument('--rollback', action='store_true')
    args = parser.parse_args()
    try:
        if args.report:
            if args.apply or args.rollback or not args.manifest:
                raise ValueError('plan first, then apply in a separate invocation')
            plan = plan_names(json.loads(args.report.read_text()), json.loads(args.manifest.read_text()))
            with args.plan.open('x') as out:
                out.write(json.dumps(plan, indent=2)+'\n')
            print(f'Planned {len(plan["changes"])} filename-only changes; USB unmodified')
        elif args.apply or args.rollback:
            if not args.manifest:
                raise ValueError('provide the output --manifest')
            plan = json.loads(args.plan.read_text())
            updated = apply_names(plan, args.plan.with_suffix('.journal.jsonl'), args.rollback)
            args.manifest.write_text(json.dumps(updated, indent=2)+'\n')
            print('Filename changes complete; game bytes preserved')
        else:
            raise ValueError('provide --report or --apply/--rollback')
    except (OSError, ValueError, KeyError) as error:
        parser.exit(1, f'rename-library: {error}\n')


if __name__ == '__main__':
    main()
