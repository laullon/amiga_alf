"""Capture actual UI bitplanes through FS-UAE 3.2.35's console debugger.

Uses emulator-only ADF builds. No desktop capture/input permissions required.
Exercises the UI's native input adapters; it does not inject physical host input.
"""
import argparse
import json
import os
from pathlib import Path
import re
import select
import struct
import subprocess
import time
import tempfile
import zlib
from decode_ui_capture import decode

ROOT = Path(__file__).resolve().parents[1]
EMULATOR = '/Applications/FS-UAE.app/Contents/MacOS/fs-uae'


def verify_banner(out):
    """Check two live Copper palettes against pixels that use each animated pen."""
    first, second = [struct.unpack('>2048H', (out / f'{stage}-palette.bin').read_bytes())
                     for stage in ('menu', 'menu-motion')]
    planes = [(out / f'menu-p{i}.bin').read_bytes() for i in range(3)]
    def changes(pen, top, bottom):
        for y in range(top, bottom):
            if first[8*y+pen] == second[8*y+pen]:
                continue
            for x in range(320):
                mask = 128 >> (x & 7)
                actual = sum(1 << i for i in range(3) if planes[i][40*y + x//8] & mask)
                if actual == pen:
                    return True
        return False

    if not changes(3, 4, 44) or not changes(7, 60, 78):
        raise RuntimeError('missing star or water animation in the menu')
    if first[78*8:] != first[:8]*(256-78) or second[78*8:] != second[:8]*(256-78):
        raise RuntimeError('animated colours leaked below the banner')
    print('Verified live star and reflection colours with unchanged idle bitplanes', flush=True)


def verify_frame_changes(out, pan_first):
    def changed_pixels(before, after):
        plane_pairs = [((out / f'{before}-p{i}.bin').read_bytes(),
                        (out / f'{after}-p{i}.bin').read_bytes()) for i in range(3)]
        for offset in range(10240):
            changed = 0
            for left, right in plane_pairs:
                changed |= left[offset] ^ right[offset]
            for bit in range(8):
                if changed & (0x80 >> bit):
                    yield ((offset % 40) * 8 + bit, offset // 40)

    cases = [
        ('category-origin', 'category-overflow', [(83, 80, 314, 99)]),
        ('menu', 'menu-motion', []),
        ('menu', 'selected', [(8, 116, 308, 128), (8, 129, 308, 141)]),
        ('selected', 'dismiss', []),
        ('dismiss', 'favourite', [(294, 129, 308, 141), (8, 241, 128, 249)]),
    ]
    for before, after, bounds in cases:
        if not (out / f'{before}-p0.bin').exists(): continue
        if before == 'category-origin' and not pan_first:
            bounds = []  # When all genres fit, both images must be identical.
        changed_regions = set()
        for x, y in changed_pixels(before, after):
            for index, (left, top, right, bottom) in enumerate(bounds):
                if left <= x < right and top <= y < bottom:
                    changed_regions.add(index)
                    break
            else:
                raise RuntimeError(f'{before} → {after}: unexpected pixel change at {x},{y}')
        # The saved-state label can stay put when the star changes.
        required = {0} if after == 'favourite' else set(range(len(bounds)))
        if not required.issubset(changed_regions):
            raise RuntimeError(f'{before} → {after}: expected changes in all affected regions')
    # Inspect the actual raster, including the saved-state text. A full
    # empty font row between divider and shortcuts wastes a game slot.
    for state in ('menu', 'favourite'):
        planes = [(out / f'{state}-p{i}.bin').read_bytes() for i in range(3)]
        rows = [y for y in range(237, 256)
                if any(any(p[40*y:40*(y+1)]) for p in planes)]
        if rows != [237, 242, 243, 244, 245, 246, 247]:
            raise RuntimeError(f'{state}: unexpected footer pixels on lines {rows}')
    print('Verified selection, dialog restoration, favourite and footer pixels', flush=True)


def run(kickstart, out=None, probe=False, adf_cache_benchmark=False, adf_cache_write_test=False, image_override=None, favourites_write_test=False, expect_saved_favourites=False):
    if favourites_write_test and (probe or adf_cache_benchmark):
        raise ValueError('favourites write test uses the ordinary UI build')
    if adf_cache_write_test and not adf_cache_benchmark:
        raise ValueError('write test requires --adf-cache-benchmark')
    if probe and adf_cache_benchmark:
        raise ValueError('cache benchmark cannot use --probe')
    mode = ('adf-cache-' if adf_cache_benchmark else 'probe-' if probe else '') + kickstart.stem
    out = (out or ROOT / 'build' / f'screenshots-{mode}').resolve()
    if any(char.isspace() for char in str(out)):
        raise ValueError('the emulator debugger requires an output path without spaces')
    out.mkdir(parents=True, exist_ok=True)
    image = ROOT / 'build' / ('ALF-emulator-smoke-adf-cache.adf' if adf_cache_benchmark
        else 'ALF-emulator-probe-smoke.adf' if probe else 'ALF-emulator-smoke.adf')
    if image_override: image = image_override.resolve()
    if not image.is_file():
        raise ValueError('build with --emulator --smoke'
            + (' --adf-cache-benchmark' if adf_cache_benchmark else ' --probe' if probe else ''))
    original_image = image.read_bytes()
    if adf_cache_benchmark:
        from adf_cache_format import image_records, decode_descriptor, DESCRIPTOR0, DESCRIPTOR1
        candidates=[]
        for slot,offset in enumerate((DESCRIPTOR0,DESCRIPTOR1)):
            try: candidates.append((slot,decode_descriptor(original_image[offset:offset+512],slot)))
            except ValueError: pass
        if not candidates: raise ValueError('benchmark has no valid cache descriptor')
        fixture_slot,fixture_descriptor=candidates[0]
        for slot,d in candidates[1:]:
            delta=(d['generation']-fixture_descriptor['generation'])&0xffffffff
            if 0<delta<0x80000000: fixture_slot,fixture_descriptor=slot,d
        fixture_records = image_records(original_image,fixture_slot)
        fixture_count = len(fixture_records)//74
    if adf_cache_write_test or favourites_write_test:
        destination_image = out / ('writable-cache.adf' if adf_cache_write_test else 'writable-favourites.adf')
        if destination_image.resolve() == image.resolve():
            raise ValueError('write tests need a separate output directory to preserve the input image')
        image = destination_image
        image.write_bytes(original_image)
    if not kickstart.is_file():
        raise ValueError('Kickstart file does not exist')
    rom = str(kickstart.resolve())
    base = out / 'fs-uae'
    command = [EMULATOR, str(ROOT / 'emulator/alf-ui.fs-uae'),
        f'--floppy_drive_0={image}', f'--kickstart_file={rom}',
        f'--base-dir={base}', '--fullscreen=0',
        '--automatic_input_grab=0', '--initial_input_grab=0', '--joystick_port_1=none',
        '--console_debugger=1', '--uae_boot_rom_uae=full', '--ntsc_mode=0', '--floppy_speed=100']
    if adf_cache_write_test or favourites_write_test: command.append('--writable_floppy_images=1')
    process = subprocess.Popen(command, cwd=ROOT, stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                               stderr=subprocess.STDOUT)
    captures = tempfile.TemporaryDirectory(prefix='alf-capture-', dir='/tmp')
    capture_dir = Path(captures.name)
    pending = b''
    transcript = bytearray()

    def prompt(timeout=40):
        nonlocal pending
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            if pending.endswith(b'>'):
                # FS-UAE's debugger truncates long command lines. Dump via a
                # short temporary path, then retain files in the requested output.
                for file in capture_dir.iterdir():
                    (out / file.name).write_bytes(file.read_bytes())
                result = pending.decode(errors='replace')
                pending = b''
                return result
            ready, _, _ = select.select([process.stdout], [], [], 1)
            if ready:
                block = os.read(process.stdout.fileno(), 8192)
                if not block:
                    raise RuntimeError(f'emulator exited before debugger prompt ({process.poll()})')
                pending += block
                transcript.extend(block)
        raise TimeoutError(f'no debugger prompt within {timeout} seconds')

    def send(command):
        command = command.replace(str(out) + '/', str(capture_dir) + '/')
        process.stdin.write((command + '\n').encode())
        process.stdin.flush()

    stages = ['splash-early', 'splash-late', 'menu', 'menu-motion', 'selected', 'launch', 'dismiss', 'favourite', 'empty', 'mouse', 'scroll', 'catalog-last', 'timing-report', 'counter-report', 'report-closed']
    if adf_cache_benchmark:
        stages = ['adf-cache-report'] + stages[2:]
    if probe:
        stages.insert(1, 'splash-seek')
        stages[3:3] = ['seek-idle', 'cylinder-crc']
        stages.insert(stages.index('launch') + 1, 'result')
    stages.insert(stages.index('selected'), 'profile-startup')
    if probe:
        stages.insert(stages.index('splash-seek'), 'mfm-active')
        stages.insert(stages.index('seek-idle'), 'mfm-idle')
        stages.insert(stages.index('mfm-idle'), 'parser')
        stages.insert(stages.index('timing-report'), 'profile-launch')
    if adf_cache_write_test: stages.append('cache-write-report')
    if not probe and not adf_cache_benchmark:
        stages.extend(['category-origin','category-overflow','category-selected','letter-jump','random-jump','favourites-view',
                       'features-report','favourites-ready','rebuild-menu'])
    pan_first = 0
    scanlines = {}
    codecs, profiles, parser_report = {}, {}, {}
    try:
        for stage in stages:
            state = prompt(240 if stage == 'cache-write-report' else 90 if stage in ('parser', 'adf-cache-report') else 40)
            addresses = re.findall(r'A0\s+([0-9A-Fa-f]{8})', state)
            elapsed = re.findall(r'A1\s+([0-9A-Fa-f]{8})', state)
            if not addresses or not elapsed:
                raise RuntimeError('debugger did not report bitmap pointer and timing')
            if stage == 'features-report':
                destination = out / 'features.bin'
                names = ['magic','failure','categories','pan_first','last_filter','startup_favourite',
                         'startup_generation','saved_generation','save_lines','pending','first_favourite','second_favourite','background_moves','max_move_lines','keyboard_checks','letter_game','random_game','input_delivery','cursor_delivery',
                         'cursor_up','cursor_down','cursor_left','cursor_right','shift_up','shift_down']
                send(f'S {destination} {elapsed[-1]} {4*len(names):x}')
                prompt()
                feature_report = dict(zip(names,struct.unpack(f'>{len(names)}I',destination.read_bytes())))
                # 160 ms bounds a direct-painted large-catalog move during
                # KS1.3 floppy task activity. Small tile-cached moves are faster;
                # this is a contention budget, not the normal cursor target.
                if (feature_report['magic'] != 0x41465531 or feature_report['failure']
                        or feature_report['categories'] < 1 or feature_report['pending']
                        or not feature_report['saved_generation']
                        or feature_report['first_favourite'] != 1 or feature_report['second_favourite'] != 1
                        or feature_report['input_delivery'] != 15 or feature_report['cursor_delivery'] != 63 or feature_report['keyboard_checks'] < 30 or feature_report['background_moves'] < 5 or feature_report['max_move_lines'] > 2500):
                    raise RuntimeError(f'native UI feature check failed: {feature_report}')
                if expect_saved_favourites and (not feature_report['startup_generation'] or feature_report['startup_favourite'] != 1):
                    raise RuntimeError('fresh boot did not apply the saved favourite override')
                pan_first = feature_report['pan_first']
                feature_report['max_move_ms'] = round(feature_report['max_move_lines'] * 0.064,3)
                feature_report['save_ms'] = round(feature_report['save_lines'] * 0.064,3)
                (out / 'features.json').write_text(json.dumps(feature_report,indent=2)+'\n')
                print(f'Verified categories and saved favourites: {feature_report}',flush=True)
                send('g')
                continue
            if stage == 'cache-write-report':
                destination = out / 'cache-write.bin'
                names = ['magic','failure','verified_bytes','source_slot','generation','records',
                         'read_calls','write_calls','read_bytes','write_bytes']
                send(f'S {destination} {elapsed[-1]} {4*len(names):x}')
                prompt()
                values = struct.unpack(f'>{len(names)}I', destination.read_bytes())
                written = dict(zip(names, values))
                (out / 'cache-write.json').write_text(json.dumps(written, indent=2)+'\n')
                if (written['magic'] != 0x41435732 or written['failure']
                        or not 0 < written['verified_bytes'] <= len(fixture_records)+511 or written['records'] != fixture_count
                        or written['source_slot'] not in (0,1) or written['generation'] < 2):
                    raise RuntimeError(f'cache write test failed: {written}')
                print(f'Verified native cache write/readback: {written}', flush=True)
                send('q')
                continue
            if stage == 'adf-cache-report':
                destination = out / 'adf-cache.bin'
                names = ['magic', 'failure', 'records', 'payload_bytes', 'read_bytes', 'read_calls',
                    'read_lines', 'copy_lines', 'crc_lines', 'validate_lines', 'load_lines',
                    'bind_lines', 'model_lines', 'draw_lines', 'splash_lines', 'startup_lines',
                    'source_slot', 'source_generation', 'free_chip', 'free_public', 'canaries',
                    'verified_entries', 'allocation_lines', 'header_lines', 'targets_verified', 'records_address', 'check_cases', 'check_failure', 'body_crc_checked', 'source_calls', 'stored_bytes', 'codec', 'unpack_lines']
                send(f'S {destination} {elapsed[-1]} {4*len(names):x}')
                prompt()
                values = struct.unpack(f'>{len(names)}I', destination.read_bytes())
                report = dict(zip(names, values))
                # Preserve a failed report too, so corruption tests retain the
                # original native rejection line and observed byte counts.
                (out / 'adf-cache.json').write_text(json.dumps(report, indent=2) + '\n')
                if (report['magic'] != 0x41444331 or report['failure']
                        or report['records'] != fixture_count or report['verified_entries'] != fixture_count
                        or report['targets_verified'] != fixture_count or report['check_failure']
                        or report['check_cases'] < 1000
                        or report['payload_bytes'] != len(fixture_records) or report['read_bytes'] != fixture_descriptor['stored']+1024
                        or report['stored_bytes'] != fixture_descriptor['stored'] or report['codec'] != fixture_descriptor['codec']
                        or report['body_crc_checked'] or report['crc_lines']
                        or report['source_calls'] != 1 or report['canaries'] != 1):
                    raise RuntimeError(f'ADF-cache benchmark failed: {report}')
                # This independent fixture oracle runs on the HOST after the
                # guest's menu timestamp. No whole-cache CRC runs on the 68000.
                loaded = out / 'loaded-records.bin'
                send(f"S {loaded} {report['records_address']:x} {report['payload_bytes']:x}")
                prompt()
                if loaded.read_bytes() != fixture_records:
                    raise RuntimeError('loaded ADF records differ from the independent host fixture')
                report['loaded_crc32_host'] = f'{zlib.crc32(loaded.read_bytes()):08x}'
                report['pal_ms'] = {name[:-6]: round(value * 0.064, 3)
                    for name, value in report.items() if name.endswith('_lines')}
                report['scope'] = 'KS1.3 A500/1MB, 100% floppy speed, splash active, actual ADF sector reads; excludes external catalog-ID DA check and cache writes'
                (out / 'adf-cache.json').write_text(json.dumps(report, indent=2) + '\n')
                print(f'Verified prepared ADF load: {report}', flush=True)
                send('g')
                continue
            if stage == 'parser':
                destination = out / 'parser.bin'
                send(f'S {destination} {elapsed[-1]} 1c')
                prompt()
                values = struct.unpack('>7I', destination.read_bytes())
                parser_report = dict(zip(['magic', 'failure_line', 'records', 'before', 'after',
                                          'before_crc', 'after_crc'], values))
                if (values[0] != 0x43415431 or values[1] or not values[2] or values[5] != values[6]):
                    raise RuntimeError(f'native parser comparison failed: {parser_report}')
                parser_report['timing_scopes'] = {'before': 'old plain parser, decoded 16KiB feeds',
                    'after': 'packed input, decrunch, CRC and current parser'}
                parser_report['before_ms'] = round(values[3] * 0.064, 3)
                parser_report['after_ms'] = round(values[4] * 0.064, 3)
                print(f'Verified native parser: {parser_report}', flush=True)
                (out / 'parser.json').write_text(json.dumps(parser_report, indent=2) + '\n')
                send('g')
                continue
            if stage.startswith(('mfm-', 'profile-')):
                destination = out / f'{stage}.bin'
                size = 48 if stage.startswith('mfm-') else 696
                send(f'S {destination} {elapsed[-1]} {size:x}')
                prompt()
                values = struct.unpack(f'>{size // 4}I', destination.read_bytes())
                if stage.startswith('mfm-'):
                    names = ['magic', 'failure_line', 'checks', 'clock_checks',
                        'reference_status', 'assembly_status', 'reference_window',
                        'assembly_window', 'cursor_window', 'reference_encode',
                        'assembly_encode', 'animation']
                    report = dict(zip(names, values))
                    if report['magic'] != 0x4d464d31 or report['failure_line'] or not report['checks']:
                        raise RuntimeError(f'{stage}: MFM differential/ABI test failed: {report}')
                    if stage == 'mfm-active' and not report['clock_checks']:
                        raise RuntimeError('fine clock rollover checks did not execute')
                    codecs[stage] = report
                    print(f"Verified {stage}: {report['checks']} native checks", flush=True)
                else:
                    version, kind, running, total = values[:4]
                    ticks, counters = values[4:24], values[24:44]
                    used, dropped = values[44:46]
                    if version != 2 or running or sum(ticks) != total or used > 128:
                        raise RuntimeError(f'{stage}: timing ledger does not reconcile')
                    profiles[stage] = {'kind': kind, 'total_pal_ticks': total,
                        'exclusive_pal_ticks': ticks, 'counters': counters,
                        'lba_trace': values[46:46+used], 'trace_dropped': dropped}
                    print(f'Verified {stage}: exclusive ticks sum to {total}', flush=True)
                send('g')
                continue
            scanlines[stage] = int(elapsed[-1], 16)
            if scanlines[stage] == 0xffffffff:
                raise RuntimeError(f'{stage}: VBlank signal did not reach the launcher task')
            bitmap = out / f'{stage}-bitmap.bin'
            send(f'S {bitmap} {addresses[-1]} 28')
            prompt()
            metadata = bitmap.read_bytes()
            stride, rows = struct.unpack_from('>2H', metadata)
            depth = metadata[5]
            if (stride, rows, depth) != (40, 256, 3):
                raise ValueError(f'unexpected live bitmap: {stride}/{rows}/{depth}')
            planes = struct.unpack_from('>3I', metadata, 8)
            for i, address in enumerate(planes):
                target = out / f'{stage}-p{i}.bin'
                send(f'S {target} {address:x} {stride*rows:x}')
                prompt()
            raster = None
            if stage not in ('timing-report', 'counter-report', 'result', 'seek-idle', 'cylinder-crc'):
                pointers = re.findall(r'A2\s+([0-9A-Fa-f]{8})', state)
                if not pointers or int(pointers[-1], 16) == 0:
                    raise RuntimeError(f'{stage}: Copper list did not bind')
                raster = out / f'{stage}-palette.bin'
                send(f'S {raster} {pointers[-1]} 1000')
                prompt()
            decode(out / stage, out / f'alf-{stage}.png', raster)
            print(f'Captured {stage}: live {stride*8}x{rows}, {depth} planes', flush=True)
            send('q' if stage == stages[-1] else 'g')
        process.wait(timeout=15)
        if process.returncode:
            raise RuntimeError(f'emulator exit {process.returncode}')
        if adf_cache_write_test:
            from adf_cache_format import OFFSET, STRIDE, DESCRIPTOR0, DESCRIPTOR1, image_records, decode_descriptor
            changed = image.read_bytes()
            slot = written['source_slot']
            header_offset = (DESCRIPTOR0, DESCRIPTOR1)[slot]
            d = decode_descriptor(changed[header_offset:header_offset+512],slot)
            if (d['identifier'] != fixture_descriptor['identifier'] or d['generation'] != written['generation']
                    or d['stored'] != written['verified_bytes'] or image_records(changed,slot) != fixture_records):
                raise RuntimeError('cache did not persist correctly in the actual ADF file')
            for i, (before, after) in enumerate(zip(original_image, changed)):
                if before != after and not (header_offset <= i < header_offset+512
                        or OFFSET+slot*STRIDE <= i < OFFSET+slot*STRIDE+303104):
                    raise RuntimeError(f'cache wrote outside its inactive reserved bank at {i}')
            print('Verified actual ADF persistence and unchanged boot/code/active bank', flush=True)
        if favourites_write_test:
            changed = image.read_bytes()
            def reserved(offset):
                return (78848 <= offset < 229376 or 236544 <= offset < 237056
                        or 242176 <= offset < 242688)
            if changed == original_image:
                raise RuntimeError('favourites did not change the actual disposable ADF')
            for i,(before,after) in enumerate(zip(original_image,changed)):
                if before != after and not reserved(i):
                    raise RuntimeError(f'favourites changed an unrelated ADF byte at {i}')
            roots = [changed[offset:offset+512] for offset in (236544,242176)]
            if not any(h[:8] == b'ALFPREF1' and zlib.crc32(h[:508]) == struct.unpack_from('>I',h,508)[0] for h in roots):
                raise RuntimeError('no valid favourites directory persisted')
            print('Verified actual favourites ADF persistence; boot, program and catalog banks unchanged',flush=True)
        if not probe and not adf_cache_benchmark:
            rebuilt = scanlines.pop('rebuild-menu')
            if not (rebuilt >> 16) or (rebuilt & 65535) != 0:
                raise RuntimeError(f'F9 did not rebuild/reset the menu: {rebuilt:08x}')
            for plane in range(3):
                if (out / f'favourites-ready-p{plane}.bin').read_bytes() != (out / f'rebuild-menu-p{plane}.bin').read_bytes():
                    raise RuntimeError('F9 rebuild did not preserve the saved favourites/menu')
            print('Verified F9 reload and exact saved-favourites menu restoration', flush=True)
        last = scanlines.pop('catalog-last')
        if not (last >> 16) or (last & 65535) != (last >> 16) - 1:
            raise RuntimeError(f'catalog count/last ID mismatch: {last:08x}')
        print(f'Verified {last >> 16} games and last game ID {last & 65535}', flush=True)
        if probe:
            # The emulator has an ordinary floppy: a failed DA probe must
            # leave the original boot disk readable and permit menu recovery.
            outcome = scanlines.pop('result')
            if outcome >> 16 or (outcome & 255) not in (6, 7) or ((outcome >> 8) & 255) != 1:
                raise RuntimeError(f'unexpected no-DA launch result: {outcome:08x}')
            print('Verified no-DA failure, fresh boot read and no disk selection', flush=True)
        if not adf_cache_benchmark and (out / 'splash-early-palette.bin').read_bytes() == (out / 'splash-late-palette.bin').read_bytes():
            raise RuntimeError('Copper colours did not animate')
        # Compare just the moving text. The counter can change independently.
        if not adf_cache_benchmark and ((out / 'splash-early-p1.bin').read_bytes()[231*40:239*40] ==
                                        (out / 'splash-late-p1.bin').read_bytes()[231*40:239*40]):
            raise RuntimeError('greetings scroller did not move')
        if not adf_cache_benchmark:
            print('Verified animated Copper colours and moving scroller', flush=True)
            scanlines['splash-setup'] = scanlines.pop('splash-early')
            scanlines.pop('splash-late')
        verify_frame_changes(out, pan_first)
        verify_banner(out)
        for plane in range(3):
            if (out / f'catalog-last-p{plane}.bin').read_bytes() != (out / f'report-closed-p{plane}.bin').read_bytes():
                raise RuntimeError('closing F10 report did not restore the menu')
        print('Verified F10 timing/counter pages and menu restoration', flush=True)
        (out / 'profiles.json').write_text(json.dumps(profiles, indent=2) + '\n')
        if codecs:
            for report in codecs.values():
                report['pal_ms'] = {name: round(report[name] * 0.064, 3) for name in
                    ['reference_status', 'assembly_status', 'reference_window',
                     'assembly_window', 'cursor_window', 'reference_encode', 'assembly_encode']}
                if report['pal_ms']['cursor_window'] > 200:
                    raise RuntimeError('assembly eight-sector decode exceeded 200 ms')
                print(f"MFM animation={report['animation']}: {report['pal_ms']}", flush=True)
            (out / 'mfm.json').write_text(json.dumps(codecs, indent=2) + '\n')
        measurements = {stage: round(count * 0.064, 3) for stage, count in scanlines.items()}
        (out / 'timing.json').write_text(json.dumps({'scanlines': scanlines, 'pal_ms': measurements}, indent=2) + '\n')
        if probe:
            # Fixed cycle-exact PAL A500 profile: these catch the prior
            # multi-second animation wait and bitwise disk CRC regressions.
            if not 1030 <= measurements['splash-seek'] <= 1450:
                raise RuntimeError('splash seek pacing exceeded the PAL A500 budget')
            if not 1030 <= measurements['seek-idle'] <= 1250:
                raise RuntimeError('idle seek pacing is outside the expected safe interval')
            if measurements['cylinder-crc'] > 400:
                raise RuntimeError('cylinder CRC exceeded its PAL A500 budget')
            for name in ['splash-setup', 'splash-seek', 'seek-idle', 'cylinder-crc', 'launch']:
                print(f"Emulated {name}: {measurements[name]:.2f} ms", flush=True)
        print(f"Emulated PAL selection redraw: {measurements['selected']:.2f} ms", flush=True)
    finally:
        if process.poll() is None:
            process.terminate()
            try:
                process.wait(timeout=10)
            except subprocess.TimeoutExpired:
                process.kill()
                process.wait()
        (out / 'smoke-transcript.txt').write_bytes(transcript)
        captures.cleanup()


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--kickstart', type=Path, default=ROOT / '.local/roms/kick34005.A500',
                        help='path to the local Kickstart ROM')
    parser.add_argument('--output', type=Path, help='directory for captures and timing')
    parser.add_argument('--probe', action='store_true', help='check expected no-DA failure and menu restoration')
    parser.add_argument('--adf-cache-benchmark', action='store_true', help='measure actual ADF prepared-record reads')
    parser.add_argument('--adf-cache-write-test', action='store_true', help='write and verify an inactive bank in a COPY of the benchmark ADF')
    parser.add_argument('--image', type=Path, help='optional emulator image, for persistence follow-up runs')
    parser.add_argument('--favourites-write-test', action='store_true', help='save favourites into a disposable ordinary UI ADF copy')
    parser.add_argument('--expect-saved-favourites', action='store_true', help='require persisted overrides at startup of the written image')
    args = parser.parse_args()
    try:
        run(args.kickstart, args.output, args.probe, args.adf_cache_benchmark, args.adf_cache_write_test, args.image, args.favourites_write_test, args.expect_saved_favourites)
    except (OSError, ValueError, RuntimeError, TimeoutError) as error:
        raise SystemExit(f'ui-smoke: {error}')
