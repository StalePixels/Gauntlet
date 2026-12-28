"""Writes gfx/pictures.json from map.json.

    python3 tools/map/pictures.py

A region has the bytes as they are on the disk. The game moves some of them
after the load, so an address here is that of the first move, not of the map.
"""
import json
import os

import memory

HERE = os.path.dirname(os.path.abspath(__file__))
TOP = os.path.join(HERE, '..', '..')
REGIONS = {'game': (0x11, 0x19, 48), 'front': (0x1A, 0x1F, 54)}
FIRST = {'game': 0x73DA, 'front': 0x8600}
SPRITES = ['ghost', 'grunt', 'demon', 'lobber', 'sorcerer', 'death', 'hero_warrior', 'hero_valkyrie', 'hero_wizard',
           'hero_elf', 'hero_common', 'shots']
TILES = ['things', 'walls0', 'walls1', 'walls2', 'walls3', 'walls4']


def spans(name):
    a, b, _ = REGIONS[name]
    return [dict(file=1, offset=memory.track(t)[0], length=4096) for t in range(a, b + 1)]


def address(name, offset):
    at = FIRST[name]
    for p in spans(name):
        if p['offset'] <= offset < p['offset'] + p['length']:
            return at + offset - p['offset']
        at += p['length']
    return None


def main():
    items = json.load(open(os.path.join(HERE, 'map.json')))['items']
    pictures, data = [], []
    for i in items:
        group, name = i['id'].split('/')
        where = i['pieces'][0]['offset']
        for region in REGIONS:
            at = address(region, where)
            if at is None:
                continue
            end = address(region, i['pieces'][-1]['offset'] + i['pieces'][-1]['length'] - 1)
            size = sum(p['length'] for p in i['pieces'])
            if end - at + 1 != size:
                raise SystemExit(i['id'] + ': its bytes are not in one piece in the region ' + region)
            if i['kind'] == 'bitmap':
                pictures.append(dict(id=i['id'], region=region, address='0x%04X' % at, kind='bitmap', width_bytes=2, height=16,
                                     sets=['tiles' if group in TILES else 'text' if group == 'digits' else 'sprites']))
            elif i['kind'] == 'font' and group == 'game':
                pictures.append(dict(id='text/game', region=region, address='0x%04X' % at, kind='font', width_bytes=1, height=8,
                                     count=106, sets=['text']))
            elif i['kind'] == 'font':
                pictures.append(dict(id='page/font', region=region, address='0x%04X' % at, kind='font', width_bytes=1, height=8,
                                     count=128, sets=['text']))
            elif i['kind'] == 'screen' and name == 'menu':
                pictures.append(dict(id='choice/picture', region=region, address='0x%04X' % at, kind='screen', sets=['choice']))
            elif i['kind'] in ('text page', 'tune', 'tunes', 'effects', 'scores', 'texts', 'state', 'table', 'shots'):
                if group == 'front' or name in ('effects', 'tunes', 'texts', 'scores', 'state', 'tables', 'part0'):
                    data.append(dict(id=group + '_' + name, region=region, address='0x%04X' % at, length=size))
    # The shots: 32 bytes each, a colour and then 12 rows of 2 bytes. 8 directions
    # for each character, the hit, and a rock in 3 sizes, where only the left half
    # of 8 rows counts.
    for n in range(36):
        name = '%s%d' % (['axe', 'sword', 'ball', 'arrow'][n // 8], n % 8) if n < 32 else ['hit', 'rock1', 'rock2', 'rock3'][n - 32]
        pictures.append(dict(id='shots/' + name, region='game', address='0x%04X' % (0xF1C2 + 32 * n + 1), kind='bitmap',
                             width_bytes=2, height=12 if n < 33 else 8, sets=['sprites']))
    # A sprite has 16 colours: those of its kind, 16 indexes each in the order of
    # SPRITES.
    sets = [dict(name='tiles', first=0, count=208), dict(name='text', first=208, count=16), dict(name='choice', first=0, count=256),
            dict(name='sprites', first=0, count=16 * len(SPRITES))]
    regions = [dict(name=r, page=p, first='0x%04X' % FIRST[r], pieces=spans(r)) for r, (_, _, p) in REGIONS.items()]
    groups = [dict(name='tiles', region='game', page=96, pages=4, pictures=TILES),
              dict(name='sprites', region='game', page=100, pages=9, pictures=SPRITES),
              dict(name='text', region='game', page=109, pages=2, pictures=['text', 'digits']),
              dict(name='page', region='front', page=111, pages=1, pictures=['page']),
              dict(name='choice', region='front', page=112, pages=6, pictures=['choice'])]
    pages = {}
    for p in pictures:
        g = next(g['name'] for g in groups if p['id'].split('/')[0] in g['pictures'])
        pages[g] = pages.get(g, 0) + p.get('width_bytes', 32) * 8 * p.get('height', 192) * p.get('count', 1)
    for g in groups:
        print(g['name'], pages[g['name']], 'pixels in', g['pages'], 'pages')
    json.dump(dict(regions=regions, groups=groups, sets=sets, pictures=pictures, data=data),
              open(os.path.join(TOP, 'gfx', 'pictures.json'), 'w'), indent=1)
    print(len(pictures), 'pictures,', len(data), 'data')


if __name__ == '__main__':
    main()
