"""Decodes every item of map.json from the file, to build/map/items/, and lists
the bytes of the file that are in no item.

    python3 tools/map/check.py        needs Pillow and the original in original/
"""
import json
import os
import sys

from PIL import Image

import level
import memory

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, '..', '..', 'build', 'map', 'items')
INK = [(v & 2 and 1, v & 4 and 1, v & 1) for v in range(8)]


def colour(attr, ink):
    c = attr & 7 if ink else attr >> 3 & 7
    return tuple((255 if attr & 64 else 192) * bool(v) for v in INK[c])


def bitmap(b, width, attr=0x47):
    im = Image.new('RGB', (width * 8, len(b) // width))
    im.putdata([colour(attr, v >> 7 - n & 1) for v in b for n in range(8)])
    return im


def screen(b):
    im = Image.new('RGB', (256, 192))
    for y in range(192):
        for x in range(256):
            v = b[(y & 7) << 8 | (y & 0x38) << 2 | (y & 0xC0) << 5 | x >> 3]
            im.putpixel((x, y), colour(b[6144 + (y >> 3) * 32 + (x >> 3)], v >> 7 - (x & 7) & 1))
    return im


def fail(item, why):
    sys.exit('%s: %s' % (item['id'], why))


def effects(item, b):
    ends = []
    for n in range(18):
        at = b[2 * n] | b[2 * n + 1] << 8
        while True:
            if n == 10 and at == len(b) - 1:    # its last bytes are the font's space
                break
            if at + 1 >= len(b):
                fail(item, 'effect %d has no end' % n)
            if not b[at]:
                break
            at += 2
        ends.append(at + 1)
    return max(ends)


def tune(item, b, at):
    """Follows one voice to its end command."""
    n = 0
    while b[at] != 0x1E:
        if not b[at] & 0x80 and b[at] > 0x1E:
            fail(item, 'a command %02X at %d' % (b[at], at))
        at += 2
        n += 1
        if at >= len(b):
            fail(item, 'a voice has no end')
    return at + 2


def main():
    disk = open(memory.DISK, 'rb').read()
    items = json.load(open(os.path.join(HERE, 'map.json')))['items']
    os.makedirs(OUT, exist_ok=True)
    used, counts, sheets, attr = bytearray(len(disk)), {}, {}, 0x47
    by_address = {i['address']: i for i in items if i['kind'] == 'bitmap'}
    tables = level.tables(memory.load()[1].data)
    for i in items:
        b = b''
        for p in i['pieces']:
            if p['offset'] < 0 or p['offset'] + p['length'] > len(disk):
                fail(i, 'is outside the file')
            b += disk[p['offset']:p['offset'] + p['length']]
            for n in range(p['offset'], p['offset'] + p['length']):
                if used[n]:
                    fail(i, 'has the byte at %d that another item has' % n)
                used[n] = 1
        k = i['kind']
        counts[k] = counts.get(k, 0) + 1
        group, name = i['id'].split('/')
        if k == 'attribute':
            attr = b[0]
        elif k == 'bitmap':
            sheets.setdefault(group, []).append(bitmap(b, i['width_bytes'], attr))
        elif k == 'screen':
            screen(b).save(os.path.join(OUT, group + '_' + name + '.png'))
        elif k == 'font':
            sheets[group + '_font'] = [bitmap(b[n:n + 8], 1) for n in range(0, len(b) - 7, 8)]
        elif k == 'level':
            v = level.Level(b, *tables)
            if not 960 <= v.end <= 1024 or v.start is None or v.walls > 4:
                fail(i, 'does not fill the map: %d cells' % v.end)
        elif k == 'effects':
            b = bytes((memory.load()[1].data[0x73DA],)) + b
            print('the effects end at %d of %d' % (effects(i, b), len(b)))
        elif k == 'tune':
            ends = [tune(i, b, 4)]               # its end stops all three voices
            print('the title tune has its first voice up to %d of %d' % (max(ends), len(b)))
        elif k == 'tunes':
            for a in (0x6B0E, 0x6B18, 0x6B46, 0x6C82, 0x6CA0, 0x6CBC):
                tune(i, b, a - 0x6A00)
        elif k == 'table' and name == 'tiles':
            for n in range(0, 510, 2):
                a = b[n] | b[n + 1] << 8
                if a and '0x%04X' % (a + 1) not in by_address and a < 0xE000:
                    if not 0x5F00 <= a < 0x6740:                # the two characters of the game
                        fail(i, 'picture %02X is no item' % (n // 2 + 1))
    for name, pics in sheets.items():
        w, h = pics[0].size
        im = Image.new('RGB', (16 * (w + 2), (len(pics) + 15) // 16 * (h + 2)), (70, 70, 70))
        for n, p in enumerate(pics):
            im.paste(p, (n % 16 * (w + 2), n // 16 * (h + 2)))
        im.resize((im.width * 3, im.height * 3), 0).save(os.path.join(OUT, name + '.png'))
    print(', '.join('%d %s' % (n, k) for k, n in sorted(counts.items())))
    free, at = [], 0
    while at < len(disk):
        if used[at]:
            at += 1
            continue
        end = at
        while end < len(disk) and not used[end]:
            end += 1
        free.append('%d:%d' % (at, end - at))
        at = end
    print('in no item:', ' '.join(free) or 'nothing')


if __name__ == '__main__':
    main()
