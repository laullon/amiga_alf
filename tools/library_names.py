"""Readable FAT filenames and compact, stable Amiga launch identities.

Folder launches select the short folder, not the physical disk filename. Keep
that distinction here so long names never enlarge the 68000 catalog records.
"""
import re
import unicodedata

SHORT_ADF = re.compile(r'[A-Z0-9_]{1,8}\.ADF')
FORBIDDEN = '<>:"/\\|?*'


def valid_disk_name(name):
    """Use a portable printable-ASCII subset of FAT long filenames."""
    return (isinstance(name, str) and 5 <= len(name) <= 255
            and name.lower().endswith('.adf') and not name.startswith('.')
            and name == name.strip() and not name.endswith((' ', '.'))
            and all(32 <= ord(c) <= 126 and c not in FORBIDDEN for c in name))


def readable_disk_names(title, count):
    """D1 Full Title.adf; pad only when a set needs two digits to sort."""
    if not isinstance(title, str) or not 1 <= count <= 99:
        raise ValueError('readable disk names require a title and 1 to 99 disks')
    title = unicodedata.normalize('NFKD', title).encode('ascii', 'ignore').decode()
    title = ''.join(' ' if c in FORBIDDEN or not 32 <= ord(c) <= 126 else c for c in title)
    title = re.sub(r'\s+', ' ', title).strip(' .') or 'Untitled'
    width = len(str(count))
    names = []
    for number in range(1, count + 1):
        prefix = f'D{number:0{width}d} '
        name = prefix + title[:255-len(prefix)-4].rstrip(' .') + '.adf'
        if not valid_disk_name(name):
            raise ValueError('cannot form a valid readable ADF filename')
        names.append(name)
    return names


def boot_key(entry, images):
    """Short record identity, never an assumed FAT-generated 8.3 alias.

    Old short-name manifests retain their key (and saved favourite identity).
    New folder imports use D01.ADF. Root launches must still name a real file.
    """
    first = images[0]
    key = entry.get('boot_key', first if SHORT_ADF.fullmatch(first) else 'D01.ADF')
    if not isinstance(key, str) or not SHORT_ADF.fullmatch(key):
        raise ValueError('boot_key must be an uppercase 8.3 ADF name')
    if not entry.get('folder') and key != first:
        raise ValueError('root launches require an actual uppercase 8.3 ADF name')
    return key
