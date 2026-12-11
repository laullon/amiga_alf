"""Join local title/genre facts and repack metadata without re-reading game ADFs.

This is an offline metadata operation, not a scraper. Preserve all launch fields
and disk fingerprints from a verified ALFCAT.BIN. After replacing game images,
use write_catalog.py instead. Ambiguous/missing facts get an explicit OTHER tab.
"""
import argparse
import collections
import copy
import csv
import json
from pathlib import Path
import re
import unicodedata
from library_names import boot_key
from packed_catalog import pack_catalog, unpack_catalog
from prepare_adf import records_from_text


def title_key(title):
    """Punctuation/articles, release versions and Roman sequel numerals only.

    Never accept fuzzy spelling similarity: different games can have near names.
    Conflicting category facts at the same priority stay unclassified.
    """
    text = unicodedata.normalize('NFKD', title).encode('ascii', 'ignore').decode().casefold()
    text = re.sub(r'\([^)]*\)|\[[^]]*\]', ' ', text)
    text = re.sub(r'\b(?:v|r)\d+[a-z0-9.]*(?:\s.*)?$', '', text).strip()
    text = re.sub(r',\s*(?:the|a|an)$', '', text).strip()
    text = re.sub(r'^(?:the|a|an)\s+', '', text)
    romans = {'ii':'2','iii':'3','iv':'4','v':'5','vi':'6','vii':'7','viii':'8','ix':'9'}
    words = re.findall(r'[a-z0-9]+', text)
    return ''.join(romans.get(word, word) for word in words)


def genre_index(rows):
    index = collections.defaultdict(list)
    for row in rows:
        genre = row['genre']
        if not re.fullmatch(r'[A-Z ]{1,9}', genre):
            raise ValueError(f'invalid genre fact: {genre}')
        key = title_key(row['title'])
        if key:
            index[key].append((int(row.get('priority') or 0), genre, row.get('source','local CSV'),row.get('year','')))
    return index


def assign_genres(manifest, plan, rows):
    result = copy.deepcopy(manifest)
    titles = {game['folder']:game['source_title'] for game in plan['games']}
    index = genre_index(rows)
    report = {'assigned':0,'unresolved':[], 'categories':{},'matches':[]}
    for game in result['games']:
        full = titles[game['folder']]
        candidates = index.get(title_key(full), [])
        year = str(game.get('year',''))
        dated = [row for row in candidates if year and row[3] == year]
        if dated:
            candidates = dated
        if candidates:
            priority = min(row[0] for row in candidates)
            best = [row for row in candidates if row[0] == priority]
            genres = {row[1] for row in best}
        else:
            best, genres = [], set()
        if len(genres) == 1:
            game['genre'] = next(iter(genres))
            game['genre_source'] = sorted({row[2] for row in best})
            report['assigned'] += 1
            report['matches'].append({'folder':game['folder'],'title':full,'genre':game['genre'],
                                      'source':game['genre_source']})
        else:
            game['genre'] = 'OTHER'
            game['genre_source'] = ['unresolved' if not genres else 'conflicting facts']
            report['unresolved'].append({'folder':game['folder'],'title':full,'candidates':sorted(genres)})
    report['categories'] = dict(sorted(collections.Counter(g['genre'] for g in result['games']).items()))
    return result, report


def repack_metadata(manifest, packed):
    """Change only genre/year/default favourite; all launch fields stay exact."""
    raw = unpack_catalog(packed)
    records_from_text(raw)  # Reject a malformed source before keeping its CRCs.
    lines = raw.decode('ascii').splitlines()
    games = manifest['games']
    if len(lines)-1 != len(games):
        raise ValueError('manifest/source counts differ')
    output = ['ALF3']
    for game, line in zip(games, lines[1:]):
        fields = line.split('|')
        images = game.get('disks', [game.get('image')])
        identity = [game['title'],game.get('folder',''),boot_key(game,images),str(len(images))]
        if fields[:4] != identity:
            raise ValueError('launch identity/order changed; regenerate with write_catalog.py')
        genre,year,fav = game.get('genre','UNKNOWN'),str(game.get('year','')),game.get('favourite',False)
        if not isinstance(fav,bool):
            raise ValueError('favourite must be true or false')
        output.append('|'.join(fields[:7]+[genre,year,str(int(fav))]))
    raw = ('\n'.join(output)+'\n').encode('ascii')
    records_from_text(raw)  # Same strict record contract as desktop prefill.
    return pack_catalog(raw)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('manifest',type=Path);p.add_argument('plan',type=Path)
    p.add_argument('genres',type=Path);p.add_argument('catalog',type=Path)
    p.add_argument('output',type=Path,help='output prefix; writes manifest, BIN and matching report')
    args=p.parse_args()
    try:
        with args.genres.open(newline='') as file: rows=list(csv.DictReader(file))
        manifest,report=assign_genres(json.loads(args.manifest.read_text()),json.loads(args.plan.read_text()),rows)
        packed=repack_metadata(manifest,args.catalog.read_bytes())
        args.output.with_suffix('.manifest.json').write_text(json.dumps(manifest,indent=2)+'\n')
        args.output.with_suffix('.BIN').write_bytes(packed)
        args.output.with_suffix('.report.json').write_text(json.dumps(report,indent=2)+'\n')
        print(json.dumps({key:report[key] for key in ('assigned','categories')}))
        print('Unresolved:',len(report['unresolved']))
    except (OSError,ValueError,KeyError) as error:
        p.exit(1,f'enrich-catalog: {error}\n')


if __name__ == '__main__':
    main()
