"""Plays the original and this game side by side, with the same levels, keys and
random numbers, and compares their state after each pass.

    python test/rules/rules.py [RUNS] [PASSES] [FIRST]

Needs the Python package z80, the original in original/, and clang or gcc as CC.
"""
import ctypes as C
import faulthandler
import os
import random
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
TOP = os.path.join(HERE, '..', '..')
sys.path.insert(0, os.path.join(TOP, 'tools', 'map'))
sys.dont_write_bytecode = True
import memory                                                       # noqa: E402
import original                                                     # noqa: E402

u8, u16 = C.c_uint8, C.c_uint16


class Shot(C.Structure):
    _fields_ = [(n, u8) for n in ('x', 'y', 'dir', 'flags')]


class Player(C.Structure):
    _fields_ = [('x', u8), ('y', u8), ('health', u8 * 2), ('score', u8 * 3)] + [(n, u8) for n in (
        'keys', 'door_keys', 'potions', 'hidden', 'news', 'level', 'look', 'state', 'picture')] + [
        ('shot', Shot)] + [(n, u8) for n in ('powers', 'stats', 'timer')] + [('hurt', u8 * 6), ('met', u8), ('met_at', u16)]


class Bag(C.Structure):
    _pack_ = 1
    _fields_ = [('at', u16), ('keys', u8)]


B = ('level map now goes pass_ view_x view_y mid_x mid_y start_x start_y frames tick tick_due health_at quiet births '
     'wait_magic magic_gen magic_ghost magic_other magic_hits magic_deaths death_score magic_by message message_by told '
     'treasure_in clock clock_part power_chance things_most poison_chance turned last_map first_map flags colours').split()


class World(C.Structure):
    _pack_ = 1
    _fields_ = [(n, u8) for n in B] + [('recent', u8 * 16), ('door_way', u8), ('door_at', u16 * 2), ('over', u8 * 2),
                                       ('pending', u8 * 2), ('bags', u8), ('bag', Bag * 8)]


class Tables(C.Structure):
    _pack_ = 1
    _fields_ = [('dir_bits', u8 * 8), ('slide', u8 * 9), ('squares', u8 * 17), ('look_of', u8 * 16), ('magic', u8 * 24),
                ('hurt', u8 * 48), ('shot_power', u8 * 12), ('fight_power', u8 * 12), ('shot_step', u8 * 16),
                ('born', u8 * 16), ('line_step', C.c_int16 * 8), ('edges', u8 * 4), ('chances', u8 * 3), ('death_score', u8)]


TABLES = dict(dir_bits=0x8418, slide=0x8460, squares=0x8469, look_of=0x7D0C, magic=0x7D1C, hurt=0x7D34, shot_power=0x7D64,
              fight_power=0x7D70, shot_step=0x7D7C, born=0x7CFE, line_step=0x7DA4, edges=0x7DB4, chances=0x84BD, death_score=0x84B3)
# where the original has what is in world_t
PLACES = dict(level=0x8403, pass_=0x8491, view_x=0x848B, view_y=0x848C, mid_x=0x848D, mid_y=0x848E, start_x=0x8492,
              start_y=0x8493, health_at=0x849F, quiet=0x84B8, births=0x84A0, wait_magic=0x84A1, treasure_in=0x84BA,
              power_chance=0x84BD, things_most=0x84BE, poison_chance=0x84BF, door_way=0x849E, bags=0x84C0)
RANDOM_R = (0xAC3C, 0xAC63, 0xB077)


def build(own_chance=False):
    out = os.path.join(TOP, 'build', 'test', 'rules-%d.dylib' % os.getpid())
    os.makedirs(os.path.dirname(out), exist_ok=True)
    src = [os.path.join(TOP, 'src', 'rules', f) for f in ('state.c', 'places.c', 'level.c', 'monsters.c', 'pass.c', 'players.c', 'shots.c') + ('chance.c',) * own_chance]
    subprocess.check_call([os.environ.get('CC', 'clang'), '-Wall', '-Wextra', '-Werror', '-O1', '-shared', '-fPIC', '-o', out] + ['-DOWN_CHANCE'] * own_chance + [
                           os.path.join(HERE, 'host.c')] + src)
    lib = C.CDLL(out)
    os.remove(out)
    return lib


class Ours:
    def __init__(self, lib, m, one, two):
        self.lib = lib
        self.world = World.in_dll(lib, 'world')
        self.player = (Player * 2).in_dll(lib, 'player')
        self.cells = (u8 * 1024).in_dll(lib, 'cells')
        self.monster = (Shot * 200).in_dll(lib, 'monster')
        self.room = (u8 * 84).in_dll(lib, 'shot_room')
        self.count = u8.in_dll(lib, 'monsters')
        self.shots = u8.in_dll(lib, 'shots')
        self.heard, self.heard_count = (u16 * 256).in_dll(lib, 'heard'), C.c_uint32.in_dll(lib, 'heard_count')
        assert C.sizeof(World) == lib.world_size() and C.sizeof(Player) == 32
        t = Tables.in_dll(lib, 'tables')
        for n, at in TABLES.items():
            f = getattr(Tables, n)
            C.memmove(C.addressof(t) + f.offset, bytes(m[at:at + f.size]), f.size)
        C.memset(C.addressof(self.world), 0, C.sizeof(World))
        C.memset(self.room, 0, 84)
        C.memset((u8 * 128).in_dll(lib, 'drained'), 0, 128)
        C.memmove(self.player, bytes(m[0x8420:0x8460]), 64)
        lib.rules_start()


class Theirs(original.Original):
    def __init__(self, one, two):
        super().__init__(one, two)
        self.seed, self.heard, self.asked = 0, [], 0

        def chance(z, r=False):
            self.asked += 1
            self.seed = self.seed * 1103515245 + 12345 & 0xFFFFFFFF
            z.a = self.seed >> 16 & (0x7F if r else 0xFF)

        def chance_r(z):
            chance(z, True)
            return z.pc + 2

        def disk(z):
            at = memory.track(z.d)[0] + 512 * (z.a & 0x0F) - 512
            self.mem[0xC000:0xC200] = self.m.disk[at:at + 512]

        def sound(z):
            self.heard.append(z.a)
            z.f &= 0xFE

        def pass_ends(z):
            z.sp += 4
            return original.STOP

        def frame(z):
            self.mem[0x847D] &= 0xFB
        self.hook(0xB532, chance)
        for at in RANDOM_R:
            assert bytes(self.mem[at:at + 2]) == b'\xed\x5f', hex(at)
            self.hook(at, chance_r)
        self.hook(0x9203, disk)
        self.hook(0xB9E8, sound)
        self.hook(0x9D02, frame)
        self.hook(0xA39A, pass_ends)
        for at in (0xA345, 0x855D, 0x92CD, 0xBB79, 0xBB64, 0xB9BE):
            self.hook(at, lambda z: None)

    def frames(self, n):
        m = self.mem
        for _ in range(n):
            m[0x8497] = m[0x8497] + 1 & 255
            if m[0x8499]:
                m[0x8499] -= 1
            if not m[0x8499]:
                m[0x847E] |= 2


def differences(t, o):
    m, w, out = t.mem, o.world, []

    def cmp(name, a, b):
        if a != b:
            out.append('%s: original %s, ours %s' % (name, a, b))
    a, b = bytes(m[0x8000:0x8400]), bytes(o.cells)
    if a != b:
        n = [i for i in range(1024) if a[i] != b[i]]
        out.append('cells: %d, first %d,%d original %02x, ours %02x' % (len(n), n[0] & 31, n[0] >> 5, a[n[0]], b[n[0]]))
    cmp('monsters', m[0x8496], o.count.value)
    n = m[0x8496]
    a, b = bytes(m[0x5C00:0x5C00 + 4 * n]), bytes(o.monster)[:4 * n]
    if a != b:
        i = next(i for i in range(4 * n) if a[i] != b[i]) // 4
        out.append('monster %d: original %s, ours %s' % (i, a[4 * i:4 * i + 4].hex(' '), b[4 * i:4 * i + 4].hex(' ')))
    cmp('shots', m[0x84A8], o.shots.value)
    n = 4 * m[0x84A8]
    cmp('shot list', bytes(m[0x5B20:0x5B20 + n]).hex(' '), bytes(o.room)[12:12 + n].hex(' '))
    for who, at in enumerate((0x8420, 0x8440)):
        a, b = bytes(m[at:at + 32]), bytes(o.player[who])
        for n, (name, _) in enumerate(Player._fields_):
            f = getattr(Player, name)
            if name != 'met_at':
                cmp('player %d %s' % (who + 1, name), a[f.offset:f.offset + f.size].hex(), b[f.offset:f.offset + f.size].hex())
    for name, at in PLACES.items():
        cmp(name, m[at], getattr(w, name))
    cmp('now', m[0x847E] & 0x7D, w.now)
    cmp('goes', m[0x847D] & 0x9B, w.goes & 0x9B)
    cmp('random numbers', t.asked, C.c_uint32.in_dll(o.lib, 'asked').value)
    cmp('sounds', t.heard[-8:], [o.heard[i & 255] for i in range(max(0, o.heard_count.value - 8), o.heard_count.value)])
    return out


def show(before, o, t):
    """What was there before the pass that differs."""
    w = o.world
    print('  view %02x %02x now %02x pass %02x sounds %s' % (w.view_x, w.view_y, w.now, w.pass_, t.heard))
    for p in before[2][:32], before[2][32:]:
        print('  player', p.hex(' '))
    print('  shots', before[1].hex(' '))
    seen = [(i // 4, before[0][i:i + 4].hex()) for i in range(0, len(before[0]), 4)
            if (before[0][i] + 3 - w.view_x & 127) < 0x46 and (before[0][i + 1] + 3 - w.view_y & 127) < 0x2E]
    print('  monsters', ' '.join('%d:%s' % v for v in seen))
    for y in range(-1, 12):
        print('  ', ' '.join('%02x' % o.cells[(w.view_y // 4 + y & 31) * 32 + (w.view_x // 4 + x & 31)] for x in range(-1, 18)))


def run(lib, seed, passes, stats):
    r = random.Random(seed)
    one, two = r.sample(range(4), 2)
    t = Theirs(one, two)
    o = Ours(lib, t.m.data, one, two)
    m, w = t.mem, o.world
    level = r.choice([1, 2, 3, 4, 5, 6, 7] + [r.randrange(8, 120) for _ in range(9)])
    m[0x8403] = w.level = level
    m[0x849E] = 0
    m[0x84BA] = w.treasure_in = r.choice((1, 3, 4))
    alone = r.random() < .3
    for who, at in enumerate((0x8420, 0x8440)):
        dead = alone and who
        m[at + 2:at + 4] = bytes((r.choice((0x20, 0x02, 0x99)), 0))
        m[at + 18] = 0xFF
        m[at + 8], m[at + 9] = r.randrange(6), r.randrange(5)
        m[at + 11] = 0xC0 if dead else 0
        m[at + 20] = 0x80 if dead else r.choice((0, 0, r.randrange(64)))
        m[at + 14] = 0
        C.memmove(C.addressof(o.player[who]), bytes(m[at:at + 32]), 32)
    t.seed = seed * 7919 + 1
    lib.seed_set(t.seed)
    t.call(0xB3E7)
    m[0x8497], m[0x849F], w.frames, w.health_at = 0, 0x40, 0, 0x40
    lib.level_choose()
    at = memory.track((w.map - 1) // 8 + 1)[0] + 512 * ((w.map - 1) % 8)
    lib.level_make(bytes(t.m.disk[at:at + 512]))
    lib.level_begin()
    d = differences(t, o)
    if d:
        print('run', seed, 'level', level, 'map', w.map, 'start\n  ' + '\n  '.join(d[:10]))
        return False
    way, fire = [0, 0], [0, 0]
    for n in range(passes):
        for who, at in enumerate((0x8420, 0x8440)):
            if r.random() < .12:
                way[who] = r.choice((0, 1, 2, 4, 8, 5, 6, 9, 10, 1, 2, 4, 8, 15))
            if r.random() < .1:
                fire[who] = r.random() < .35
            k = way[who] | 0x10 * fire[who] | (0x20 if r.random() < .03 else 0)
            m[at + 7] = o.player[who].keys = k
        before = [bytes(o.monster)[:4 * o.count.value], bytes(o.room)[12:12 + 4 * o.shots.value], bytes(o.player)]
        t.call(0x8503)
        lib.rules_pass()
        m[0x8491] = m[0x8491] + 1 & 255
        t.frames(4)
        lib.rules_frames(4)
        for c in t.heard:
            stats[c] = stats.get(c, 0) + 1
        if os.environ.get('TRACE'):
            print(n, 'door %02x %02x' % (m[0x849E], w.door_way), bytes(m[0x849A:0x849E]).hex(), [hex(v) for v in w.door_at])
        d = differences(t, o)
        if d:
            print('run', seed, 'level', level, 'map', w.map, 'pass', n, 'keys %02x %02x' % (m[0x8427], m[0x8447]) + '\n  ' + '\n  '.join(d[:10]))
            if os.environ.get('SHOW'):
                show(before, o, t)
            return False
        t.heard.clear()
        o.heard_count.value = 0
        if w.goes & 0x80:
            break
    stats['passes'] = stats.get('passes', 0) + n + 1
    return True


if __name__ == '__main__':
    faulthandler.dump_traceback_later(int(os.environ.get('LIMIT', 55)), exit=True)
    runs, passes, first = [int(v) for v in sys.argv[1:4]] + [20, 300, 0][len(sys.argv) - 1:]
    lib, stats, bad = build(), {}, 0
    for s in range(first, first + runs):
        bad += not run(lib, s, passes, stats)
        if bad >= 5:
            break
    print('runs that differ: %d of %d. Passes compared: %d' % (bad, s + 1 - first, stats.pop('passes', 0)))
    print('sounds of the original:', ' '.join('%s:%d' % (k, v) for k, v in sorted(stats.items())))
    sys.exit(bool(bad))
