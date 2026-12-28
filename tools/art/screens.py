"""The two full screens: the loading screen and the choice of character.

The original has two colours in each cell of 8 x 8 and dots for the tones
between. Here the dots are tones: how many of them there are around a pixel says
how light it is, between the two colours of its place.
"""
W, H = 256, 192


class Screen:
    def __init__(self, b):
        self.b = b

    def ink(self, x, y):
        x, y = max(0, min(255, x)), max(0, min(191, y))
        return self.b[(y & 7) << 8 | (y & 0x38) << 2 | (y & 0xC0) << 5 | x >> 3] >> (7 - (x & 7)) & 1

    def attr(self, x, y):
        return self.b[6144 + (y >> 3) * 32 + (x >> 3)]

    def colours(self, x, y):
        a = self.attr(x, y)
        return (a & 7) + (8 if a & 64 else 0), (a >> 3 & 7) + (8 if a & 64 else 0)


def mix(a, b, t):
    return tuple(max(0, min(7, int(p + (q - p) * t + .5))) for p, q in zip(a, b))


def dots(s, x, y):
    """1 where the pixel is one of a pattern of dots."""
    v = s.ink(x, y)
    return sum(s.ink(x + a, y + b) != v for a, b in ((1, 0), (-1, 0), (0, 1), (0, -1))) >= 2 \
        and sum(s.ink(x + a, y + b) == v for a, b in ((1, 1), (-1, -1), (1, -1), (-1, 1))) >= 2


def tone(s, x, y):
    """0 to 1: the light of a place."""
    if not dots(s, x, y):
        return float(s.ink(x, y))
    n = [s.ink(x + a, y + b) for a in (-2, -1, 0, 1, 2) for b in (-2, -1, 0, 1, 2)]
    return sum(n) / len(n)


def finish(pixels):
    """RGB pixels, 0 to 7 each, to indexes and a palette. 227 stays free."""
    index, palette, out = {}, [(0, 0, 0)] * 256, []
    free = [n for n in range(256) if n != 227]
    for row in pixels:
        line = []
        for c in row:
            if c == (7, 0, 7):
                c = (7, 1, 7)               # that colour is a hole in Layer 2
            if c not in index:
                if len(index) == len(free):
                    c = min(index, key=lambda k: sum((a - b) ** 2 for a, b in zip(k, c)))
                else:
                    index[c] = free[len(index)]
                    palette[index[c]] = c
            line.append(index[c])
        out.append(line)
    return out, palette


NIGHT = (0, 0, 1)
SPECTRUM = [(0, 0, 0), (0, 0, 5), (5, 0, 0), (5, 0, 5), (0, 5, 0), (0, 5, 5), (5, 5, 0), (5, 5, 5),
            (0, 0, 0), (0, 0, 7), (7, 0, 0), (7, 0, 7), (0, 7, 0), (0, 7, 7), (7, 7, 0), (7, 7, 7)]


def loading(disk):
    s = Screen(disk[114176:118272] + disk[118528:121344])
    out = []
    for y in range(H):
        row = []
        for x in range(W):
            t = tone(s, x, y)
            ink, paper = s.colours(x, y)
            if not ink & 7 or (y >= 120 and ink & 7 == 2):      # dark lines on a colour: the other way round
                ink, paper, t = paper, ink, 1 - t
            a, b = SPECTRUM[paper], SPECTRUM[ink]
            if y >= 120:                    # the name, on red
                letter = mix((7, 7, 3), (0, 4, 1), max(0, min(1, (y - 126) / 60)))
                a = letter if paper & 7 in (4, 6) else a
                b = letter if ink & 7 in (4, 6) else b
                red = mix((6, 1, 0), (2, 0, 0), (y - 120) / 72)
                a = red if paper in (2, 10) else a
                b = red if ink in (2, 10) else b
            if y < 120:
                a = NIGHT                       # one dark for all cells: no squares
            if y >= 120:
                pass
            elif ink in (7, 15):
                # skin: the bodies and faces of the two
                k = ((x - 40) ** 2 + (y - 60) ** 2) ** .5 / 110 if x < 128 else ((x - 200) ** 2 + (y - 60) ** 2) ** .5 / 110
                b = mix((7, 5, 4), (5, 3, 2), min(1, k))
            elif ink in (5, 13):
                if y < 80 and (30 < x < 90 or 180 < x < 225):       # helmets
                    b = mix((7, 7, 7), (3, 4, 6), y / 80)
                elif 88 < x < 136 and 60 < y < 100:                 # the iron ball
                    b = (6, 6, 7)
                else:                                               # the wall
                    b = mix((3, 4, 5), (1, 2, 3), y / 120)
            elif ink in (1, 9):
                b = mix((2, 3, 7), (1, 1, 5), y / 120)
            elif ink in (2, 10):
                b = mix((7, 3, 1), (5, 0, 0), y / 120)
            elif ink in (6, 14):
                b = mix((7, 7, 3), (6, 4, 0), y / 120)
            row.append(mix(a, b, t))
        out.append(row)
    return finish(out)


def choice(region):
    first, data = region
    s = Screen(data[0xA500 - first:0xA500 - first + 6912])
    out = []
    light = {2: ((7, 2, 1), (3, 0, 0)), 4: ((3, 7, 2), (0, 3, 0)), 5: ((2, 6, 7), (0, 2, 4)), 6: ((7, 6, 1), (4, 3, 0)),
             1: ((3, 4, 7), (0, 0, 3)), 7: ((7, 7, 7), (3, 3, 3)), 3: ((7, 3, 7), (3, 0, 3)), 0: ((0, 0, 0), (0, 0, 0))}
    for y in range(H):
        row = []
        for x in range(W):
            t = tone(s, x, y)
            ink, paper = s.colours(x, y)
            k = min(1, (((x - 128) / 160) ** 2 + ((y - 90) / 120) ** 2) ** .5)
            b = mix(light[ink & 7][1], light[ink & 7][0], k)
            a = mix(light[paper & 7][1], light[paper & 7][0], k)
            if ink & 7 == 7:
                b = (7, 7, 7)
            row.append(mix(a, b, t))
        out.append(row)
    return finish(out)
