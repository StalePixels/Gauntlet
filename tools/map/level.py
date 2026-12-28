"""The levels of the original, decoded from the disk.

A level is one sector of 512 bytes: level n, from 1, is sector (n-1)%8 of track
(n-1)/8+1. `Level` has its map of 32 x 32 cells, its start and its monsters, as
they are before the random parts: the choice of one exit, the turn of the map,
and the things that the game adds.
"""
from memory import track

UP, RIGHT, DOWN, LEFT = 1, 2, 4, 8      # a wall cell: the sides that join a wall
ALONE = 0x10                            # a wall cell that joins none
TRAPPED = 0x80                          # a wall that a trap takes away
DOOR_ACROSS, DOOR_DOWN, EXIT, START, MONSTER = 0x11, 0x12, 0x36, 0x3F, 0x40


def sector(disk, n):
    return disk[track((n - 1) // 8 + 1)[0] + 512 * ((n - 1) % 8):][:512]


def sides(at):
    """The cells above, right, below and left. The map joins at its edges."""
    x, y = at & 31, at >> 5
    return [(y - 1 & 31) << 5 | x, y << 5 | x + 1 & 31, (y + 1 & 31) << 5 | x, y << 5 | x - 1 & 31]


class Level:
    def __init__(self, s, steps, edges):
        """steps: the cell steps of the 8 directions, from 0x7DA4. edges: the
        lines around a map that does not join, 4 bytes from 0x7DB4."""
        self.cells, self.monsters, self.start, self.steps = bytearray(1024), [], None, steps
        flags, colours, lines = s[1], s[2], s[3]
        self.hurt, self.stun, self.one_exit = bool(flags & 1), bool(flags & 2), bool(flags & 4)
        self.walls, self.wrap_x, self.wrap_y = flags >> 3 & 7, bool(flags & 0x40), bool(flags & 0x80)
        self.colour, self.side = colours >> 3 & 7, colours >> 6 & 1
        self.kind = 0
        self.lines(s[4:4 + lines])
        self.lines(edges[:3 if self.wrap_y else 4])
        rest = (s[0] - lines - 4 & 255) or 256
        if colours & 0x80 and s[0] >= lines + 4:
            rest += 256
        self.size = 4 + lines + rest
        self.things(s[4 + lines:self.size])

    def lines(self, b):
        """Two bytes of one kind are a place: x, y. Another byte is a line from
        there: a direction and a length."""
        i, at = 0, 0
        while i < len(b):
            same = 1
            while i + same < len(b) and b[i + same] >> 5 == b[i] >> 5:
                same += 1
            if same == 2 or same > 3:
                self.kind, at = b[i] & 0xE0, (b[i + 1] & 31) << 5 | b[i] & 31
                self.line(at)
                i += 2
            else:
                way = b[i] >> 5
                if self.kind < 0xC0 and self.kind != 0x20:
                    self.kind = 0x80 if way & 2 else 0x40
                for _ in range((b[i] & 31) + 1):
                    at += self.steps[way]
                    self.line(at)
                i += 1

    def line(self, at):
        if self.kind >= 0xC0:
            self.wall(at)
        else:
            self.put(at, {0x80: DOOR_ACROSS, 0x40: DOOR_DOWN}.get(self.kind, EXIT))

    def wall(self, at):
        c, mine = self.cells, 0
        for n, to in enumerate(sides(at)):
            if 0 < c[to] & 0x7F <= ALONE:
                c[to] = c[to] & (0x80 if c[to] & 0x7F == ALONE else 0xFF) | (DOWN, LEFT, UP, RIGHT)[n]
                mine |= 1 << n
        c[at] = (mine or ALONE) | (TRAPPED if self.kind == 0xC0 else 0)

    def put(self, at, what):
        c = self.cells
        if what == START:
            self.start = 4 * (at & 31), 4 * (at >> 5)
        elif what >= MONSTER:
            self.monsters.append((4 * (at & 31), 4 * (at >> 5), (what >> 1 & 0x1C | what & 3) << 3))
        was, c[at] = c[at] & 0x7F, what if what < START else 0
        if 0 < was <= ALONE:
            for n, to in enumerate(sides(at)):
                if 0 < c[to] & 0x7F <= ALONE:
                    c[to] &= ~(DOWN, LEFT, UP, RIGHT)[n]
                    if not c[to] & 0x7F:
                        c[to] |= ALONE

    def things(self, b):
        at, what = 0, 0
        for v in b:
            if v >= 0x80:
                at += (v & 0x7F) + 1
            elif v >= 0x13:
                what = v
                self.put(at, what)
                at += 1
            else:
                for _ in range(v + 1):
                    self.put(at, what)
                    at += 1
        self.end = at


def tables(m):
    steps = [int.from_bytes(m[0x7DA4 + 2 * n:0x7DA6 + 2 * n], 'little', signed=True) for n in range(8)]
    return steps, m[0x7DB4:0x7DB8]


if __name__ == '__main__':
    import memory
    m = memory.load()[1]
    t = tables(m.data)
    for n in range(1, 129):
        v = Level(sector(m.disk, n), *t)
        print(n, 'side', v.side, 'size', v.size, 'cells', v.end, 'start', v.start, 'monsters', len(v.monsters), 'walls', v.walls, 'colour', v.colour)
