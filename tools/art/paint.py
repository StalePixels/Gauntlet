"""Paints all pictures of the game over those of the original, to art/.

    python tools/art/paint.py [GROUP ...]       needs Pillow and the original

It reads the shapes from the original at run time and has only colours and rules
of its own. The light comes from the top left. See README.md here.
"""
import json
import os
import sys

from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
TOP = os.path.join(HERE, '..', '..')
sys.path.insert(0, HERE)
CLEAR = 227

disk = open(os.path.join(TOP, 'original', 'Gauntlet.dsk'), 'rb').read()
tables = json.load(open(os.path.join(TOP, 'gfx', 'pictures.json')))
regions = {}
for r in tables['regions']:
    regions[r['name']] = (int(r['first'], 16), b''.join(disk[p['offset']:p['offset'] + p['length']] for p in r['pieces']))


def rgb(c):
    """(r, g, b), 0 to 7 each, as the Next shows it."""
    return tuple(v * 255 // 7 for v in c)


def ramp(dark, light, n):
    return [tuple(round(a + (b - a) * i / max(1, n - 1)) for a, b in zip(dark, light)) for i in range(n)]


class Picture:
    """The original's pixels, and what each of them is."""

    def __init__(self, p):
        first, data = regions[p['region']]
        at, self.w, self.h = int(p['address'], 16) - first, p['width_bytes'] * 8, p['height'] * p.get('count', 1)
        n = p['width_bytes']
        self.ink = [[data[at + y * n + (x >> 3)] >> (7 - (x & 7)) & 1 for x in range(self.w)] for y in range(self.h)]
        self.id = p['id']
        rows = [y for y in range(self.h) if any(self.ink[y])]
        self.top, self.bottom = (rows[0], rows[-1]) if rows else (0, 1)
        set_ = [(x, y) for y in range(self.h) for x in range(self.w) if self.ink[y][x]]
        self.cx = sum(x for x, _ in set_) / max(1, len(set_))
        self.outside = self.flood()

    def on(self, x, y):
        return 0 <= x < self.w and 0 <= y < self.h and self.ink[y][x]

    def flood(self):
        """The paper that the edge of the picture reaches."""
        seen, todo = set(), [(x, y) for x in range(self.w) for y in range(self.h)
                             if (x in (0, self.w - 1) or y in (0, self.h - 1)) and not self.ink[y][x]]
        while todo:
            x, y = todo.pop()
            if (x, y) in seen or not (0 <= x < self.w and 0 <= y < self.h) or self.ink[y][x]:
                continue
            seen.add((x, y))
            todo += [(x + 1, y), (x - 1, y), (x, y + 1), (x, y - 1)]
        return seen

    def checker(self, x, y):
        """A pixel of a pattern of single dots: half a tone in the original."""
        v = self.on(x, y)
        return sum(self.on(x + a, y + b) != v for a, b in ((1, 0), (-1, 0), (0, 1), (0, -1))) >= 3 \
            and any(self.on(x + a, y + b) == v for a, b in ((1, 1), (-1, -1), (1, -1), (-1, 1)))

    def light(self, x, y):
        """0 dark to 3 light, from the edges around an ink pixel."""
        n = 1
        if not self.on(x, y - 1) or not self.on(x - 1, y):
            n += 1
        if not self.on(x - 1, y - 1) and not self.on(x, y - 1):
            n += 1
        if not self.on(x, y + 1) or not self.on(x + 1, y):
            n -= 1
        return max(0, min(3, n))

    def between(self, x, y):
        """Paper with ink on both sides: a line of the drawing, not the ground."""
        return (x, y) not in self.outside or (self.on(x - 1, y) and self.on(x + 1, y)) or (self.on(x, y - 1) and self.on(x, y + 1)) \
            or (self.on(x - 1, y - 1) and self.on(x + 1, y + 1)) or (self.on(x + 1, y - 1) and self.on(x - 1, y + 1))

    def near(self, x, y):
        return self.on(x - 1, y) or self.on(x + 1, y) or self.on(x, y - 1) or self.on(x, y + 1)

    def part(self, y):
        """0 at the top of the figure, 1 at its bottom."""
        return (y - self.top) / max(1, self.bottom - self.top)


# --- figures: 16 colours each. 1 is the edge, then ramps of 4, dark to light. ---

BLACK = (0, 0, 0)
SKIN = [(4, 2, 1), (5, 3, 2), (6, 4, 3), (7, 5, 4)]


def slice_of(main, second, third, accent, white=(7, 7, 7)):
    return [BLACK, (1, 0, 1)] + main + second + third + [accent, white]


MAIN, SECOND, THIRD, ACCENT, WHITE = 2, 6, 10, 14, 15
BOARD = (1, 2, 5)                       # of an exit, for its last pictures
FIGURES = {
    #                     cloth or body                         hair, or a second cloth               skin, or metal
    'ghost': slice_of(ramp((2, 3, 5), (7, 7, 7), 4), ramp((1, 2, 4), (4, 5, 7), 4), ramp((0, 1, 3), (3, 4, 6), 4), (0, 0, 3)),
    'grunt': slice_of(ramp((4, 2, 0), (7, 5, 2), 4), ramp((3, 1, 1), (6, 4, 3), 4), SKIN, (7, 6, 0)),
    'demon': slice_of(ramp((3, 0, 0), (7, 3, 1), 4), ramp((2, 0, 1), (5, 1, 1), 4), ramp((4, 3, 0), (7, 7, 3), 4), (7, 7, 0)),
    'lobber': slice_of(ramp((0, 2, 0), (4, 7, 2), 4), ramp((1, 1, 0), (5, 4, 1), 4), SKIN, (7, 0, 0)),
    'sorcerer': slice_of(ramp((2, 0, 3), (6, 3, 7), 4), ramp((1, 0, 2), (4, 1, 6), 4), SKIN, (7, 7, 1)),
    'death': slice_of(ramp((1, 1, 1), (3, 3, 4), 4), ramp((2, 3, 2), (6, 7, 6), 4), ramp((2, 2, 3), (6, 6, 7), 4), (7, 0, 0)),
    'hero_warrior': slice_of(ramp((3, 0, 0), (7, 2, 1), 4), ramp((2, 1, 0), (6, 3, 1), 4), SKIN, BOARD),
    'hero_valkyrie': slice_of(ramp((0, 1, 4), (3, 6, 7), 4), ramp((4, 3, 0), (7, 7, 2), 4), SKIN, BOARD),
    'hero_wizard': slice_of(ramp((4, 2, 0), (7, 7, 1), 4), ramp((3, 3, 4), (7, 7, 7), 4), SKIN, BOARD),
    'hero_elf': slice_of(ramp((0, 2, 0), (3, 7, 1), 4), ramp((2, 1, 0), (5, 3, 1), 4), SKIN, BOARD),
    'hero_common': slice_of(ramp((3, 2, 0), (7, 7, 2), 4), ramp((4, 1, 0), (7, 5, 1), 4), ramp((2, 2, 5), (6, 7, 7), 4), (7, 7, 7)),
    'shots': slice_of(ramp((2, 2, 3), (7, 7, 7), 4), ramp((3, 1, 0), (6, 4, 1), 4), ramp((5, 0, 0), (7, 7, 1), 4), (7, 4, 0)),
}


def figure(p, group, way, color):
    """Paints the ink with color(p, x, y, way), which gives a ramp, and the lines
    and the edge around it dark."""
    out = [[CLEAR] * p.w for _ in range(p.h)]
    base = 16 * list(FIGURES).index(group)
    for y in range(p.h):
        for x in range(p.w):
            if p.ink[y][x]:
                c = color(p, x, y, way)
                out[y][x] = base + (c + p.light(x, y) if c < ACCENT else c)
            elif p.between(x, y) or p.near(x, y):
                out[y][x] = base + 1
    return out


def face(p, x, y, way, low, high):
    """The front of a head between two parts of the height, by where he looks."""
    if not low <= p.part(y) < high or abs(x - p.cx) > 3.5:
        return False
    if way in (3, 4, 5):
        return p.part(y) >= low + (high - low) * .45
    return x > p.cx + 1 if way == 2 else x < p.cx - 1 if way == 6 else False


def hero(cloth, hair, boots, bare):
    def color(p, x, y, way):
        t = p.part(y)
        if t < .34 and abs(x - p.cx) < 4.5:
            return THIRD if face(p, x, y, way, 0, .34) else hair
        if t > .84:
            return boots
        if abs(x - p.cx) >= 4.5 and t < .7:
            return THIRD
        if bare and .34 <= t < .6:
            return THIRD
        return cloth
    return color


def grunt(p, x, y, way):
    t = p.part(y)
    if p.checker(x, y):
        return SECOND
    if t < .3:
        return SECOND
    if .3 <= t < .55 and abs(x - p.cx) < 4:
        return THIRD if way in (2, 3, 4, 5, 6) else SECOND
    return THIRD if abs(x - p.cx) >= 5 else MAIN


def demon(p, x, y, way):
    if way in (3, 4, 5) and y <= p.top + 3 and abs(x - 7.5) > 3:
        return THIRD
    return SECOND if p.checker(x, y) or abs(x - 7.5) > 6 else MAIN


def sorcerer(p, x, y, way):
    if face(p, x, y, way, .1, .42):
        return THIRD
    return SECOND if p.part(y) < .3 else MAIN


FIGURE_COLOR = {
    'ghost': lambda p, x, y, way: SECOND if p.part(y) > .75 else MAIN,
    'grunt': grunt,
    'demon': demon,
    'lobber': lambda p, x, y, way: SECOND if p.part(y) > .7 else MAIN,
    'sorcerer': sorcerer,
    'hero_warrior': hero(MAIN, SECOND, SECOND, True),
    'hero_valkyrie': hero(MAIN, SECOND, SECOND, False),
    'hero_wizard': hero(MAIN, SECOND, MAIN, False),
    'hero_elf': hero(MAIN, MAIN, SECOND, False),
    'hero_common': lambda p, x, y, way: (MAIN, SECOND, THIRD)[int(((x - 7.5) ** 2 + (y - 7.5) ** 2) ** .5) // 3 % 3],
}


def death(p):
    """The original draws only the lines of his cloak: they are its light folds,
    and what they enclose is dark cloth."""
    out = [[CLEAR] * p.w for _ in range(p.h)]
    base = 16 * list(FIGURES).index('death')
    for y in range(p.h):
        for x in range(p.w):
            if p.ink[y][x]:
                out[y][x] = base + (THIRD if abs(x - 7.5) > 5 and p.part(y) < .5 else SECOND) + (3 if y < 5 else 2 if y < 10 else 1)
            elif (x, y) not in p.outside:
                out[y][x] = base + MAIN + (1 if p.on(x - 1, y) or p.on(x, y - 1) else 0)
            elif p.near(x, y):
                out[y][x] = base + 1
    return out


def leaving(p, group, n):
    """The turn on an exit: the figure, and more and more of the board."""
    way = n % 8
    plain = figure(p, group, way, FIGURE_COLOR[group])
    if n < 2:
        return plain
    base = 16 * list(FIGURES).index(group)
    for y in range(16):
        for x in range(16):
            edge = x in (0, 15) or y in (0, 15)
            letters = 2 <= y <= 6 and (x < 6 or x > 9)
            if edge or (p.ink[y][x] and (letters or n > 5)):
                plain[y][x] = base + (WHITE if p.ink[y][x] else ACCENT)
            elif not p.ink[y][x]:
                plain[y][x] = base + (1 if p.between(x, y) and 6 <= x <= 9 else ACCENT)
    return plain


def shot(p, name):
    base = 16 * list(FIGURES).index('shots')
    kind = name.rstrip('0123456789')
    out = [[CLEAR] * p.w for _ in range(p.h)]
    main = {'axe': MAIN, 'sword': MAIN, 'ball': THIRD, 'arrow': SECOND, 'hit': THIRD, 'rock': SECOND}[kind]
    for y in range(p.h):
        for x in range(p.w):
            if kind == 'rock' and x > 7:
                continue
            if p.ink[y][x]:
                v = p.light(x, y)
                if kind in ('ball', 'hit'):
                    v = max(0, 3 - int(((x - p.cx) ** 2 + (y - (p.top + p.bottom) / 2) ** 2) ** .5 / (1.6 if kind == 'ball' else 2.4)))
                out[y][x] = base + main + v
            elif p.near(x, y) and kind not in ('ball', 'hit'):
                out[y][x] = base + 1
    return out


# --- things on the floor: indexes 24 to 207 -------------------------------------

THING_RAMPS = {}
tile_palette = [BLACK] * 24


def material(name, dark, light, n=5):
    THING_RAMPS[name] = len(tile_palette)
    tile_palette.extend(ramp(dark, light, n))


material('wood', (2, 1, 0), (6, 4, 2))
material('gold', (3, 2, 0), (7, 7, 2))
material('meat', (3, 0, 0), (7, 4, 3))
material('bone', (3, 3, 2), (7, 7, 6))
material('grey', (1, 1, 1), (6, 6, 6))
material('steel', (1, 2, 3), (6, 7, 7))
material('cyan', (0, 2, 3), (3, 7, 7))
material('magenta', (2, 0, 2), (7, 3, 7))
material('green', (0, 2, 0), (4, 7, 2))
material('red', (3, 0, 0), (7, 3, 2))
material('blue', (0, 0, 2), (2, 4, 7))
material('white', (3, 3, 4), (7, 7, 7))
material('jug', (3, 1, 0), (7, 5, 2))
material('board', (0, 1, 3), (1, 3, 6))
material('thatch', (2, 1, 0), (6, 5, 2))
material('glow', (1, 1, 5), (5, 7, 7))
material('dark', (0, 0, 0), (2, 1, 1), 3)
tile_palette += [BLACK] * (208 - len(tile_palette))


def paint(p, color, ground=None):
    """color gives (material, lighter or darker). ground does the same for the
    paper; without it the floor shows, with a dark edge around the thing."""
    out = [[CLEAR] * p.w for _ in range(p.h)]
    for y in range(p.h):
        for x in range(p.w):
            if p.ink[y][x]:
                name, more = color(p, x, y)
                out[y][x] = THING_RAMPS[name] + max(0, min(4, p.light(x, y) + 1 + more))
            elif ground:
                name, v = ground(p, x, y)
                out[y][x] = THING_RAMPS[name] + v
            elif p.between(x, y) or p.near(x, y):
                out[y][x] = THING_RAMPS['dark']
    return out


def bottle(glass):
    def color(p, x, y):
        if y < 2:
            return 'wood', 0
        if y < 6:
            return 'steel', 0
        return glass, (1 if x < 6 and y < 11 else -1 if x > 10 or y > 13 else 0)
    return color


def board(p, x, y):
    return 'board', 3 if y < 2 else 2 if y < 8 else 1


THINGS = {
    'treasure': lambda p, x, y: ('gold', 0) if y in (4, 5) or x in (7, 8) or p.checker(x, y) else ('wood', 0),
    'cider': lambda p, x, y: ('wood', 0) if y < 3 else ('jug', 0),
    'poison': lambda p, x, y: ('wood', 0) if y < 3 else ('jug', 0),
    'food': lambda p, x, y: ('bone', 0) if x + y > 21 or (x > 10 and y > 9) else ('meat', 0) if x + y > 5 else ('bone', 1),
    'potion': bottle('cyan'), 'potion_hard': bottle('gold'), 'armour': bottle('gold'), 'pickup': bottle('magenta'),
    'magic': bottle('green'), 'shot_power': bottle('red'), 'shot_speed': bottle('white'), 'fight': bottle('cyan'),
    'hide': lambda p, x, y: ('gold', 0) if y < 9 and x > 6 else ('steel', 0),
    'key': lambda p, x, y: ('gold', 0), 'keys': lambda p, x, y: ('gold', 0) if y < 8 else ('jug', 0),
    'bones1': lambda p, x, y: ('bone', 0), 'bones2': lambda p, x, y: ('bone', 0), 'bones3': lambda p, x, y: ('bone', 0),
    'exit': lambda p, x, y: ('white', 1), 'exit4': lambda p, x, y: ('white', 1), 'exit8': lambda p, x, y: ('white', 1),
    'trap1': lambda p, x, y: ('glow', 1), 'trap2': lambda p, x, y: ('glow', 1), 'trap3': lambda p, x, y: ('glow', 1),
}
for n in (1, 2, 3):
    THINGS['transporter%d' % n] = lambda p, x, y: ('red', 0) if (x - 7.5) ** 2 + (y - 7.5) ** 2 < 14 else ('gold', 0)
    THINGS['house%d' % n] = lambda p, x, y: ('thatch', 0) if p.checker(x, y) else ('white', 0) if 4 < y < 13 and 3 < x < 12 else ('grey', 0)
GROUND = {'exit': board, 'exit4': board, 'exit8': board}
for n in (1, 2, 3):
    GROUND['transporter%d' % n] = lambda p, x, y: ('dark', 1) if (x - 7.5) ** 2 + (y - 7.5) ** 2 < 64 else ('dark', 0)
    GROUND['house%d' % n] = lambda p, x, y: ('thatch', 1) if p.checker(x, y) else ('red', 1 if 4 < y < 13 and 3 < x < 12 else 0)


def door(p, name):
    """Planks, darker away from the light, with iron at the joint."""
    out = [[CLEAR] * 16 for _ in range(16)]
    for y in range(16):
        for x in range(16):
            along, across = (x, y) if name == 'door_across' else (y, x)
            if p.ink[y][x]:
                v = p.light(x, y) + 1
                out[y][x] = THING_RAMPS['wood'] + min(4, v + (1 if along % 5 == 1 else 0)) if along % 8 else THING_RAMPS['steel'] + 2
            elif p.near(x, y) or p.between(x, y):
                out[y][x] = THING_RAMPS['dark']
    return out


def wall(p):
    """The top is 1 to 8 and the side 9 to 15, of the colours of the level."""
    out = [[0] * 16 for _ in range(16)]
    for y in range(16):
        for x in range(16):
            up, left = p.on(x, y - 1) or y == 0, p.on(x - 1, y) or x == 0
            down, right = p.on(x, y + 1) or y == 15, p.on(x + 1, y) or x == 15
            if p.ink[y][x]:
                v = 5
                if not up or not left:
                    v = 8 if not up and not left else 7
                elif not down or not right:
                    v = 3
                elif (x * 5 + y * 3) % 11 == 0:
                    v = 4
                out[y][x] = v
            else:
                v = 12
                if y and p.on(x, y - 1):
                    v = 9               # in the shadow under a stone
                elif x and p.on(x - 1, y):
                    v = 10
                elif y < 15 and p.on(x, y + 1):
                    v = 14
                elif x < 15 and p.on(x + 1, y):
                    v = 13
                out[y][x] = v
    return out


# --- the files --------------------------------------------------------------------

def save(name, pixels, palette):
    im = Image.new('P', (len(pixels[0]), len(pixels)))
    im.putdata([v for row in pixels for v in row])
    flat = []
    for n in range(256):
        flat += (255, 0, 255) if n == CLEAR else rgb(palette[n]) if n < len(palette) else (0, 0, 0)
    im.putpalette(flat)
    to = os.path.join(TOP, 'art', name + '.png')
    os.makedirs(os.path.dirname(to), exist_ok=True)
    im.save(to)


def text_palette():
    return [BLACK] * 208 + ramp((0, 0, 0), (7, 7, 7), 16)


def main():
    import screens
    only = sys.argv[1:]
    figures = [c for f in FIGURES.values() for c in f]
    levels = ramp((3, 2, 0), (7, 6, 2), 8) + ramp((2, 0, 0), (6, 1, 0), 7) + ramp((1, 1, 1), (3, 2, 2), 8)
    tiles = [BLACK] + levels + tile_palette[24:]
    for q in tables['pictures']:
        group, name = q['id'].split('/')
        if (only and group not in only) or group == 'choice':
            continue
        p = Picture(q)
        if group == 'shots':
            save(q['id'], shot(p, name), figures)
        elif group == 'death':
            save(q['id'], death(p), figures)
        elif group in FIGURES:
            digits = ''.join(c for c in name if c.isdigit())
            if name.startswith('turn'):
                save(q['id'], leaving(p, group, int(digits)), figures)
            else:
                save(q['id'], figure(p, group, int(digits[-1]), FIGURE_COLOR[group]), figures)
        elif group.startswith('walls') or name.startswith('soft'):
            save(q['id'], wall(p), tiles)
        elif name.startswith('door'):
            save(q['id'], door(p, name), tiles)
        elif group == 'things':
            save(q['id'], paint(p, THINGS[name], GROUND.get(name)), tiles)
        else:                               # letters: light at the top
            h = 16 if group == 'digits' else 8
            save(q['id'], [[208 + (15 - (y % h) * 9 // h if p.ink[y][x] else 1) for x in range(p.w)] for y in range(p.h)], text_palette())
    if not only or 'loading' in only:
        save('loading/screen', *screens.loading(disk))
    if not only or 'choice' in only:
        save('choice/picture', *screens.choice(regions['front']))


if __name__ == '__main__':
    main()
