"""Bounded, read-only HxC v2 slot-mode inspector, based on pinned FF inc/hxc.h."""
import struct
from pathlib import Path

MAX_CONFIG_SIZE = 16 * 1024 * 1024


def inspect_config(path):
    with Path(path).open('rb') as stream:
        data = stream.read(MAX_CONFIG_SIZE + 1)
    if len(data) > MAX_CONFIG_SIZE:
        raise ValueError('config exceeds the inspector limit of 16 MiB')
    return inspect_bytes(data)


def inspect_bytes(data):
    if len(data) < 512:
        raise ValueError('truncated HxC header: expected at least 512 bytes')
    if not data[:16].startswith(b'HXCFECFGV2.'):
        raise ValueError('only HxC v2 configuration is supported')
    if data[31]:
        raise ValueError('indexed mode is not a slot-assignment table')
    map_sector, capacity, slots_sector, drives, current, _ = struct.unpack_from('<6I', data, 64)
    if not 1 <= capacity <= 1000:
        raise ValueError('slot capacity must be 1..1000 for the inspected FlashFloppy')
    if drives not in (1, 2):
        raise ValueError('inspector supports one or two drives per slot')
    map_start, slots_start = map_sector * 512, slots_sector * 512
    slots_end = slots_start + capacity * drives * 64
    if min(map_start, slots_start) < 512:
        raise ValueError('slot map or records overlap the header')
    if map_start + 512 > len(data) or slots_end > len(data):
        raise ValueError('slot map or record region extends beyond the file')
    if map_start < slots_end and slots_start < map_start + 512:
        raise ValueError('slot map overlaps the records')
    warnings = ['Cluster references are not checked against the USB FAT volume.',
                'This inspection does not prove that a disk is mounted or bootable.']
    assigned = [{'slot': 0, 'source': 'root AUTOBOOT.HFE (presence not checked)', 'drives': []}]
    for slot in range(1, capacity):
        if not data[map_start + slot // 8] & (0x80 >> (slot % 8)):
            continue
        records = []
        for drive in range(drives):
            offset = slots_start + (slot * drives + drive) * 64
            kind, attributes, cluster, size, name = struct.unpack_from('<3sBII52s', data, offset)
            # FAT name encoding is unknown; preserve bytes alongside a readable view.
            name = name.split(b'\0', 1)[0]
            records.append({'drive': chr(ord('A') + drive),
                            'type': kind.decode('ascii', errors='replace'),
                            'attributes': attributes, 'first_cluster': cluster, 'size': size,
                            'name': name.decode('ascii', errors='replace'), 'name_hex': name.hex()})
            if drive == 0 and cluster < 2:
                warnings.append(f'Slot {slot} drive A has a non-data cluster reference.')
        assigned.append({'slot': slot, 'drives': records})
    valid = {entry['slot'] for entry in assigned}
    if current not in valid:
        warnings.append('Selected slot is outside the assigned slot set.')
    if data[29] & 4:
        warnings.append('Startup flag requests slot zero during firmware configuration initialization.')
    return {'schema': 'alf.hxc-inspection.v0', 'version': 2, 'capacity': capacity,
            'drives_per_slot': drives, 'selected_slot': current,
            'startup_slot_zero': bool(data[29] & 4), 'startup_ejected': bool(data[29] & 16),
            'assigned_slots': assigned, 'warnings': warnings}
