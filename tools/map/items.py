"""Writes map.json: every item of the original, with its pieces in the file.

    python3 tools/map/items.py
"""
import json
import os

import memory

HERE = os.path.dirname(os.path.abspath(__file__))
items = []


def pieces(place, at, n):
    out = []
    for p in place[at:at + n]:
        assert p >= 0, 'a byte at %04x is not from the file' % at
        if out and out[-1]['offset'] + out[-1]['length'] == p:
            out[-1]['length'] += 1
        else:
            out.append({'file': 1, 'offset': p, 'length': 1})
    return out


def add(name, kind, m, at, n, **more):
    items.append(dict(id=name, kind=kind, pieces=pieces(m.place, at, n), address='0x%04X' % at, **more))


def raw(name, kind, offset, n, **more):
    items.append(dict(id=name, kind=kind, pieces=[{'file': 1, 'offset': offset, 'length': n}], **more))


THINGS = {0x11: 'door_across', 0x12: 'door_down', 0x13: 'treasure', 0x14: 'cider', 0x15: 'food', 0x16: 'potion',
          0x17: 'potion_hard', 0x18: 'hide', 0x19: 'armour', 0x1A: 'pickup', 0x1B: 'magic', 0x1C: 'shot_power',
          0x1D: 'shot_speed', 0x1E: 'fight', 0x1F: 'key', 0x20: 'bones1', 0x21: 'bones2', 0x22: 'bones3', 0x23: 'house1',
          0x24: 'house2', 0x25: 'house3', 0x31: 'poison', 0x32: 'keys', 0x33: 'soft1', 0x34: 'soft2', 0x35: 'soft3',
          0x36: 'exit', 0x37: 'exit4', 0x38: 'exit8'}
MONSTERS = ['ghost', 'grunt', 'demon', 'lobber', 'sorcerer', 'death']
HEROES = ['warrior', 'valkyrie', 'wizard', 'elf']


seen = {}


def tile(name, m, at, used):
    """A picture and its attribute. The lobber has one picture for several
    directions: it is one item, and the other names are in its `also`."""
    if at in seen:
        seen[at].setdefault('also', []).append(name)
        return
    add(name + '_colour', 'attribute', m, at, 1)
    add(name, 'bitmap', m, at + 1, 32, width_bytes=2, height=16, used_by=used)
    seen[at] = items[-1]


def main():
    disk = open(memory.DISK, 'rb').read()
    front, game = memory.load()
    loaded = memory.Memory(disk)
    loaded.tracks(0x11, 0x19, 0x6000)
    loaded.move(0x6001, 0x73DB, 0x8800)
    g = game.data

    raw('disk/header', 'dsk header', 0, 256)
    at = 256
    for t in range(40):
        raw('disk/track%02x' % t, 'dsk track header', at, 256)
        at += 4864 if t == 0 else 4352
    raw('disk/boot', 'code', 512, 512, address='0xFE00', used_by='the +3')
    raw('disk/empty', 'empty', 1024, 4096)
    for n in range(1, 129):
        raw('level/%03d' % n, 'level', memory.track((n - 1) // 8 + 1)[0] + 512 * ((n - 1) % 8), 512)
    for t in range(0x20, 0x28):
        raw('cpc/track%02x' % t, 'the Amstrad CPC version', memory.track(t)[0], 4096)

    f = front
    add('loading/screen', 'screen', f, 0x8600, 6912, used_by='0xC254')
    add('front/font', 'font', f, 0xA100, 1024, used_by='0xC8A4, from the space')
    add('front/menu', 'screen', f, 0xA500, 6912, used_by='0xC2EE')
    add('front/beeper', 'code', f, 0xC000, 0x1F2, used_by='0xC2A2, the title tune with no AY')
    add('front/code', 'code', f, 0xC1F2, 0xCC62 - 0xC1F2)
    add('front/notes', 'table', f, 0xCC62, 0xCD62 - 0xCC62, used_by='0xCAF4')
    add('front/tune', 'tune', f, 0xCD62, 0xCE3E - 0xCD62, used_by='0xC93A')
    add('front/code2', 'code', f, 0xCE3E, 0xCE71 - 0xCE3E)
    for n, a in (('credits', 0xCE71), ('controls', 0xD189), ('keys', 0xD4C2)):
        add('front/' + n, 'text page', f, a, 24 * 33, used_by='0xC83C')
    end = 0xD4C2 + 24 * 33
    add('front/rest', 'not used', f, end, 0xE600 - end, used_by='space for the picture under a window')

    m = loaded
    add('game/lead', 'not used', m, 0x6000, 1)
    # its first byte, at 0x73DA, is the one that was loaded there: that of 0x87B4
    add('sound/effects', 'effects', m, 0x73DB, 0x77B0 - 0x73DB, used_by='0xB9E8')
    add('game/font', 'font', m, 0x77B0, 0x7B00 - 0x77B0, used_by='0xB67D, from the space')
    add('game/tiles', 'table', m, 0x7B00, 510, used_by='the plotters: the address of each picture')
    add('game/tables', 'table', m, 0x7CFE, 0x7DB8 - 0x7CFE)
    add('game/texts', 'texts', m, 0x7DB8, 0x7F1B - 0x7DB8, used_by='0x8A08: a length, then the text')
    add('game/gap', 'not used', m, 0x7F1B, 0x8400 - 0x7F1B, used_by='space: levels played, names; then the map at 0x8000')
    add('game/state', 'state', m, 0x8400, 0x8503 - 0x8400)
    add('game/code', 'code', m, 0x8503, 0x8826 - 0x8503)
    add('game/scores', 'scores', m, 0x8826, 0x8916 - 0x8826, used_by='0x869F: 4 characters, 10 entries of 6 bytes')
    add('game/code2', 'code', m, 0x8916, 0xB952 - 0x8916)
    add('sound/clicks', 'beeper effects', m, 0xB952, 0xB9BE - 0xB952)
    add('game/code3', 'code', m, 0xB9BE, 0xC000 - 0xB9BE)
    for n, h in enumerate(HEROES):
        for k in range(32):
            name = 'hero_%s/%s%d' % (h, 'walk%d_' % (k // 8) if k < 24 else 'turn', k % 8)
            tile(name, m, 0xC000 + 0x420 * n + 33 * k, '0xA205')
    for n in range(9):
        add('shots/part%d' % n, 'shots', m, 0xF1C2 + 0x80 * n, 0x80, used_by='0x8DD2')
    # from here the picture's address is the one that the game uses, 0xF80 higher
    d = game
    table = [g[0x7B00 + 2 * i] | g[0x7B01 + 2 * i] << 8 for i in range(255)]
    for i, name in THINGS.items():
        tile('things/' + name, d, table[i - 1], 'picture %02X' % i)
    for n in range(3):
        tile('things/transporter%d' % (n + 1), d, 0xE129 + 33 * n, 'picture 30')
        tile('things/trap%d' % (n + 1), d, 0xE37B + 33 * n, 'picture 2F')
    for k, name in enumerate(MONSTERS):
        for i in range(24):
            tile('%s/walk%d_%d' % (name, i // 8, i % 8), d, table[0x3F + 24 * k + i], 'picture %02X' % (0x40 + 24 * k + i))
    for i in range(6):
        tile('hero_common/appear%d' % (i + 1), d, 0xF45E + 33 * i, 'pictures D0 and E8')
    for w in range(5):
        for i in range(16):
            tile('walls%d/%s' % (w, format(i, '04b')), d, 0xF524 + 0x210 * w + 33 * i, 'picture %02X' % (i or 16))
    for i in range(14):
        tile('digits/' + ('0123456789LEV'[i] if i < 13 else 'colon'), d, 0xBE32 + 33 * i, '0x8AB0')
    add('sound/player', 'code', loaded, 0xF642 + 0x2D8, 0x25B, used_by='beeper tunes')
    add('sound/tunes', 'tunes', loaded, 0xF642, 0x2D8, used_by='0xBB84')
    json.dump({'file': 'Gauntlet.dsk', 'items': items}, open(os.path.join(HERE, 'map.json'), 'w'), indent=0)
    print(len(items), 'items')


if __name__ == '__main__':
    main()
