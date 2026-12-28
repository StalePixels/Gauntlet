"""The floor and the colours of the walls. Nothing here is from the original.

    python3 tools/art/own.py        writes src/view/floor.inc and walls.inc
"""
import os

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'src', 'view')


def colour(r, g, b):
    """0 to 7 each, as RRRGGGBB."""
    return r << 5 | g << 2 | b >> 1


def ramp(dark, light, n):
    out = []
    for i in range(n):
        t = i / (n - 1)
        out.append(colour(*[round(a + (b - a) * t) for a, b in zip(dark, light)]))
    return out


# For each of the 8 colours of a level: the top of the wall, its side, the floor.
# From dark to light. The order is that of the pairs at 0x7D9C.
LEVELS = [
    (((3, 2, 0), (7, 6, 2)), ((2, 0, 0), (6, 1, 0)), ((1, 1, 1), (3, 2, 2))),       # yellow on red
    (((3, 3, 3), (7, 7, 7)), ((0, 1, 0), (1, 5, 1)), ((1, 1, 0), (3, 3, 2))),       # white on green
    (((0, 2, 3), (2, 7, 7)), ((0, 0, 2), (1, 2, 7)), ((1, 1, 1), (2, 3, 3))),       # cyan on blue
    (((3, 0, 3), (7, 3, 7)), ((0, 0, 2), (1, 2, 7)), ((1, 1, 1), (3, 2, 3))),       # magenta on blue
    (((3, 2, 0), (7, 6, 2)), ((0, 0, 2), (1, 2, 7)), ((1, 1, 1), (2, 2, 3))),       # yellow on blue
    (((1, 1, 1), (4, 4, 4)), ((2, 0, 2), (6, 1, 6)), ((1, 1, 1), (3, 2, 3))),       # black on magenta
    (((3, 3, 3), (7, 7, 7)), ((2, 0, 2), (6, 1, 6)), ((1, 1, 1), (3, 2, 2))),       # white on magenta
    (((3, 3, 3), (7, 7, 7)), ((2, 0, 0), (6, 1, 0)), ((1, 1, 1), (3, 2, 2))),       # white on red
]

# Four flagstones of 8 x 8, each with a light edge at its top and left and a dark
# joint at its bottom and right. 0 to 7: an index of the floor's ramp.
STONES = [
    ['44444442', '43333332', '43343332', '43333332', '43333232', '43333332', '43333332', '22222222'],
    ['44444432', '42222222', '42222322', '42222222', '42122222', '42222222', '32222222', '22222222'],
    ['44444432', '42222222', '42232222', '42222222', '42222222', '42222122', '32222222', '22222222'],
    ['44444442', '43333332', '43333332', '43233332', '43333332', '43333432', '43333332', '22222222'],
]


def main():
    with open(os.path.join(OUT, 'walls.inc'), 'w') as f:
        f.write('/* From tools/art/own.py. */\n')
        for n, (top, side, ground) in enumerate(LEVELS):
            c = ramp(*top, 8) + ramp(*side, 7) + ramp(*ground, 8)
            f.write('    { ' + ', '.join('0x%02X' % (v if v != 0xE3 else 0xE2) for v in c) + ' }' + (',' if n < 7 else '') + '\n')
    with open(os.path.join(OUT, 'floor.inc'), 'w') as f:
        f.write('/* From tools/art/own.py. */\n')
        for y in range(16):
            line = STONES[y // 8 * 2][y & 7] + STONES[y // 8 * 2 + 1][y & 7]
            f.write('    ' + ', '.join(str(16 + int(v)) for v in line) + (',' if y < 15 else '') + '\n')


if __name__ == '__main__':
    main()
