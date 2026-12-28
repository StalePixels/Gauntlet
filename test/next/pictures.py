"""The sprite patterns in the RAM of the Next, against the PNGs in art/.

    python test/next/pictures.py        machine.py has the variables it needs
"""
import json
import os
import sys
import tempfile

from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
TOP = os.path.abspath(os.path.join(HERE, '..', '..'))
sys.path.insert(0, HERE)
sys.dont_write_bytecode = True
import machine                                                      # noqa: E402


def pattern(name, down=0):
    im = Image.open(os.path.join(TOP, 'art', name + '.png'))
    px = [[0 if v == 227 else v & 15 for v in im.crop((0, y, 16, y + 1)).tobytes()] for y in range(im.height)]
    px = [[0] * 16] * down + px + [[0] * 16] * (16 - down - im.height)
    return bytes(r[x] << 4 | r[x + 1] for r in px for x in range(0, 16, 2))


def main():
    ids = [p['id'] for p in json.load(open(os.path.join(TOP, 'gfx', 'pictures.json')))['pictures']]
    want = []
    for k in ('ghost', 'grunt', 'demon', 'lobber', 'sorcerer', 'death'):
        want += ['%s/walk%d_%d' % (k, s, 0 if k == 'lobber' else d) for s in range(3) for d in range(8)]
    for h in ('warrior', 'valkyrie', 'wizard', 'elf'):
        want += ['hero_%s/walk%d_%d' % (h, s, d) for s in range(3) for d in range(8)] + ['hero_%s/turn%d' % (h, d) for d in range(8)]
    want += ['hero_common/appear%d' % n for n in range(1, 7)] + [i for i in ids if i.startswith('shots/')]
    with tempfile.TemporaryDirectory() as d:
        out = machine.run(os.path.join(HERE, 'pictures.lua'), 90, OUT=d)
        try:
            hard, attr = [open(os.path.join(d, n), 'rb').read() for n in ('patterns', 'attributes')]
            data = b''.join(open(os.path.join(d, 'page%d' % p), 'rb').read() for p in range(120, 125))
        except OSError:
            sys.exit('no pages:\n' + out[-800:])
    bad = [n for n, name in enumerate(want)
           if data[128 * n:128 * n + 128] != pattern(name, 0 if 'rock' in name or 'shots' not in name else 2)]
    print('%d patterns, %d wrong' % (len(want), len(bad)), [want[n] for n in bad[:8]])
    known = {pattern(name, 0 if 'rock' in name or 'shots' not in name else 2): name for name in want}
    shown = []
    for n in range(128):
        a = attr[8 * n:8 * n + 8]
        if a[3] & 0x80:
            at = (a[3] & 63) * 256 + (128 if a[4] & 0x40 else 0)
            shown.append((a[0], a[1], known.get(hard[at:at + 128], 'NO PICTURE')))
    lost = [v for v in shown if v[2] == 'NO PICTURE']
    print('%d sprites show, %d with no picture' % (len(shown), len(lost)), shown[:6])
    bad += lost
    if os.environ.get('SHOW') and bad:
        n = bad[0] if isinstance(bad[0], int) else 0
        print('attributes', attr[:16].hex(' '))
        print(data[128 * n:128 * n + 32].hex(' '), '\n', pattern(want[n]).hex(' ')[:95])
    if os.environ.get('SHOW'):
        print(out[-1500:])
    sys.exit(bool(bad))


if __name__ == '__main__':
    main()
