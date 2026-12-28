"""Every thing that moves, in the sprite hardware: the state of the rules and the
sprites that it asks for, against the memory of the sprites and their patterns.

    python test/next/sprites.py [MAP ...]       default: crowded maps
"""
import ctypes as C
import os
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(HERE, '..', 'rules'))
sys.dont_write_bytecode = True
import machine                                                      # noqa: E402
import pictures                                                     # noqa: E402
import rules                                                        # noqa: E402

KINDS = ['ghost', 'grunt', 'demon', 'lobber', 'sorcerer', 'death']
UP, DOWN, LEFT, RIGHT = 1, 2, 4, 8


def check(level):
    with tempfile.TemporaryDirectory() as top:
        d = os.path.join(top, 'states')
        os.mkdir(d)
        out = machine.run(os.path.join(HERE, 'scene.lua'), 78, SCENE=level, SEED=level, AT='', TOUGH=1, ROOM=0, POKES='', ROOM_AT=0,
                          FIRST=rules.World.first_map.offset, STATES=d, WORLD=C.sizeof(rules.World))
        states = [open(os.path.join(d, n), 'rb').read() for n in sorted(os.listdir(d))]
        longest = open(os.path.join(top, 'longest%d' % level)).read() if states else ''
    if not states:
        return level, 0, 0, ['no states: ' + out[-300:]], 0, ''
    known = {}
    for k in KINDS:
        for s in range(3):
            for w in range(8):
                known.setdefault(pictures.pattern('%s/walk%d_%d' % (k, s, 0 if k == 'lobber' else w)), (k, s, 0 if k == 'lobber' else w))
    bad, most, seen = [], 0, 0
    for s in states:
        w = rules.World.from_buffer_copy(s)
        at = C.sizeof(rules.World)
        count, monsters = s[at], s[at + 1:at + 801]
        attr, pat = s[at + 801:at + 1825], s[at + 1825:]
        have = {}
        for n in range(128):
            a = attr[8 * n:8 * n + 8]
            if a[3] & 0x80:
                p = pat[(a[3] & 63) * 256 + (128 if a[4] & 0x40 else 0):][:128]
                have.setdefault((a[0] + 256 * (a[2] & 1), a[1]), []).append(known.get(p, 'other'))
        want = 0
        for n in range(count):
            x, y, look, flags = monsters[4 * n:4 * n + 4]
            sx, sy = (x - w.view_x + 8 & 127) - 8, (y - w.view_y + 8 & 127) - 8
            if flags & 8 or not (-3 <= sx < 64 and -3 <= sy < 40):
                continue
            want += 1
            k = KINDS[look >> 5]
            name = (k, (2 if flags & 0x80 else 1) if flags & 0x40 else 0, 0 if k == 'lobber' else look & 7)
            if name not in have.get((sx * 4 + 32, sy * 4 + 32), []):
                bad.append('%s at %d,%d is not there: %s' % (name, sx, sy, have.get((sx * 4 + 32, sy * 4 + 32))))
        most, seen = max(most, want), seen + want
    return level, len(states), most, bad, seen, longest


if __name__ == '__main__':
    levels = [int(v) for v in sys.argv[1:]] or [21, 44, 72, 98]
    with ThreadPoolExecutor(4) as pool:
        results = list(pool.map(check, levels))
    for r in results:
        print('map %d: %d pictures, %d monsters at most, %d wrong, the longest pass took %s ms' % (r[0], r[1], r[2], len(r[3]), r[5]), r[3][:3])
    sys.exit(any(r[3] or not r[1] for r in results))
