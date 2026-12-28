"""The rules in the NEX against the same rules on this computer: the compiler
for the Next has faults that a test on the computer cannot see.

    python test/next/lockstep.py [LEVEL] [PASSES] [SEED]

machine.py has the variables that it needs.
"""
import ctypes as C
import os
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
TOP = os.path.abspath(os.path.join(HERE, '..', '..'))
sys.path.insert(0, os.path.join(TOP, 'test', 'rules'))
sys.path.insert(0, HERE)
sys.dont_write_bytecode = True
import rules                                                        # noqa: E402
import machine                                                      # noqa: E402


def main():
    level, passes, seed = [int(v) for v in sys.argv[1:4]] + [1, 400, 1][len(sys.argv) - 1:]
    lib = rules.build(own_chance=True)
    t = rules.Theirs(0, 1)
    o = rules.Ours(lib, t.m.data, 0, 1)
    size = C.sizeof(rules.World)
    with tempfile.TemporaryDirectory() as d:
        log = os.path.join(d, 'log')
        out = machine.run(os.path.join(HERE, 'lockstep.lua'), 60 + passes // 8, LOG=log, PASSES=passes, LEVEL=level, SEED=seed, WORLD=size)
        data = open(log, 'rb').read() if os.path.exists(log) else b''
    one = size + 64 + 1024 + 1 + 800 + 1 + 84 + 128 + 4 + 2
    steps = [data[i:i + one] for i in range(0, len(data) - one + 1, one)]
    if len(steps) < 2:
        sys.exit('the game did not play:\n' + out[-1500:])
    a, b = C.c_uint16.in_dll(lib, 'chance_a'), C.c_uint16.in_dll(lib, 'chance_b')

    def put(s):
        at = 0
        for to, n in ((o.world, size), (o.player, 64), (o.cells, 1024), (o.count, 1), (o.monster, 800), (o.shots, 1), (o.room, 84),
                      ((C.c_uint8 * 128).in_dll(lib, 'drained'), 128), (a, 2), (b, 2)):
            C.memmove(C.addressof(to), s[at:at + n], n)
            at += n
        return s[at]

    def get():
        return [bytes(o.world), bytes(o.player), bytes(o.cells), bytes(o.count), bytes(o.monster)[:4 * o.count.value],
                bytes(o.shots), bytes(o.room)[12:12 + 4 * o.shots.value]]
    same = skipped = 0
    levels = set()
    for n in range(len(steps) - 1):
        ticks = put(steps[n])
        levels.add((o.world.level, o.world.map))
        lib.chance_stir(ticks)
        lib.rules_pass()
        lib.rules_frames(4)
        if o.world.goes & 0x84:                     # a message or the end: more happens before the next pass
            skipped += 1
            continue
        ours = get()
        put(steps[n + 1])
        theirs = get()
        for p in ours, theirs:                      # the keys are those of the next pass
            k = bytearray(p[1])
            k[7] = k[39] = 0
            p[1] = bytes(k)
        if ours != theirs:
            print('pass %d, level %d, map %d:' % (n, o.world.level, o.world.map))
            for name, x, y in zip(('world', 'players', 'cells', 'count', 'monsters', 'shots', 'shot list'), ours, theirs):
                if x != y:
                    i = next((i for i in range(min(len(x), len(y))) if x[i] != y[i]), min(len(x), len(y)))
                    print('  %s from byte %d: computer %s, Next %s' % (name, i, x[i:i + 8].hex(' '), y[i:i + 8].hex(' ')))
            sys.exit(1)
        same += 1
    print('passes equal: %d, not compared: %d, levels and maps: %s, late: %d' % (same, skipped, sorted(levels), steps[-1][-1]))


if __name__ == '__main__':
    main()
