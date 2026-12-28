"""The memory of the original, as its loader and its start-up leave it, with the
place in the disk image of every byte.

    front   after the first load: the title, the credits, the character choice
    game    when the game starts at 0xB36F, after its own moves

Each is (data, place): 65536 bytes, and the offset in the file of each byte, or
-1 for a byte that is not from the file.
"""
import os

DISK = os.path.join(os.path.dirname(__file__), '..', '..', 'original', 'Gauntlet.dsk')


def track(t):
    """The place of the data of a track, and its length. Track 0 has 9 sectors."""
    return (512, 4608) if t == 0 else (256 + 4864 + (t - 1) * 4352 + 256, 4096)


class Memory:
    def __init__(self, disk):
        self.disk = disk
        self.data = bytearray(65536)
        self.place = [-1] * 65536

    def tracks(self, first, last, to):
        for t in range(first, last + 1):
            at, n = track(t)
            self.data[to:to + n] = self.disk[at:at + n]
            self.place[to:to + n] = range(at, at + n)
            to += n

    def move(self, src, dst, n):
        """LDIR or LDDR, in the direction that keeps the source."""
        d, p = bytes(self.data[src:src + n]), self.place[src:src + n]
        self.data[dst:dst + n], self.place[dst:dst + n] = d, p

    def fill(self, at, n, value=0):
        self.data[at:at + n] = bytes([value]) * n
        self.place[at:at + n] = [-1] * n


def start(m, one, two):
    """The moves of the code at 0xBDAA. one and two are the characters, 0 to 3."""
    m.move(0xF642, 0x4000, 0x535)
    m.move(0xF1C2, 0x4800, 0x480)
    m.move(0xC000, 0x5F00, 0x1080)
    m.move(0xEFF4, 0x8000, 0x1CE)
    m.move(0xEFF3 - 0x1F73, 0xFF73 - 0x1F73, 0x1F74)
    for n in range(9):
        m.move(0x4800 + 0x80 * n, m.data[0xBEC4 + 2 * n] | m.data[0xBEC5 + 2 * n] << 8, 0x80)
    m.move(0x5F00 + 0x420 * one, 0xC000, 0x420)
    m.move(0x5F00 + 0x420 * two, 0xC420, 0x420)
    for at, who in (0x8433, one), (0x8453, two):
        for n in 0, 1:
            m.data[at + 2 * n] = m.data[0xBED6 + 2 * who + n]
            m.place[at + 2 * n] = m.place[0xBED6 + 2 * who + n]
    m.move(0xC000, 0x5F00, 0x840)
    m.move(0x4000, 0x6A00, 0x2D8)
    m.move(0x42D8, 0x6740, 0x25B)
    m.fill(0x4000, 0x1800)
    m.move(0xE199, 0xFF74, 0x14)
    m.move(0x8000, 0xBE32, 0x1CE)


def load(name=DISK, one=0, two=1):
    disk = open(name, 'rb').read()
    front = Memory(disk)
    front.tracks(0x1A, 0x1F, 0x8600)
    game = Memory(disk)
    game.data[:], game.place[:] = front.data, front.place
    game.tracks(0x11, 0x19, 0x6000)
    game.move(0x6001, 0x73DB, 0x8800)
    start(game, one, two)
    return front, game


if __name__ == '__main__':
    f, g = load()
    out = os.path.join(os.path.dirname(__file__), '..', '..', 'build', 'map')
    open(os.path.join(out, 'front.mem'), 'wb').write(f.data)
    open(os.path.join(out, 'game.mem'), 'wb').write(g.data)
