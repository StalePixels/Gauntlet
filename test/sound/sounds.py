"""Compares the registers of the AY after each frame: the original's players
against src/sound.c. The three tunes to their ends, and effects at random times.

    python test/sound/sounds.py        needs z80, the original, and CC or clang
"""
import ctypes as C
import faulthandler
import os
import random
import subprocess
import sys

TOP = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..')
sys.path.insert(0, os.path.join(TOP, 'tools', 'map'))
sys.dont_write_bytecode = True
import memory                                                       # noqa: E402
import original                                                     # noqa: E402

faulthandler.dump_traceback_later(50, exit=True)


class Theirs(original.Original):
    def __init__(self, front):
        super().__init__()
        self.regs, self.reg = bytearray(16), 0
        if front:
            self.mem[0x8600:0xE600] = bytes(memory.load()[0].data[0x8600:0xE600])

        def out(port, v):
            if port & 0xC002 == 0xC000:
                self.reg = v & 15
            elif port & 0xC002 == 0x8000:
                self.regs[self.reg] = v
        self.z.set_output_callback(out)


def build():
    out = os.path.join(TOP, 'build', 'test', 'sound-%d.dylib' % os.getpid())
    os.makedirs(os.path.dirname(out), exist_ok=True)
    f = os.path.join(TOP, 'lib', 'gitinit2gameshit', 'src')
    subprocess.check_call([os.environ.get('CC', 'clang'), '-Wall', '-O1', '-shared', '-fPIC', '-I' + os.path.join(TOP, 'src'), '-I' + f,
                           '-o', out, os.path.join(TOP, 'test', 'sound', 'host.c')])
    lib = C.CDLL(out)
    os.remove(out)
    return lib


def main():
    lib = build()
    regs = (C.c_uint8 * 16).in_dll(lib, 'regs')
    front, game = memory.load()
    lib.data_set(bytes(game.data[0x73DA:0x73DA + 984]), bytes(game.data[0x6A00:0x6A00 + 728]), bytes(front.data[0xCC62:0xCC62 + 476]))
    bad = 0

    def compare(name, t, frame):
        a, b = bytes(t.regs[:11]), bytes(regs[:11])
        if a[7] & 0x38 == 0x38:                 # no noise: its period does not matter
            a, b = a[:6] + a[7:], b[:6] + b[7:]
        if a != b:
            print('%s, frame %d\n  original %s\n  ours     %s' % (name, frame, a.hex(' '), b.hex(' ')))
        return a == b

    for name, n, start, each, on in (('title', 3, 0xC93A, 0xC993, 0xC933), ('level', 1, 0xBB64, 0xBA98, 0xBDA6),
                                     ('room', 2, 0xBB79, 0xBA98, 0xBDA6)):
        t = Theirs(n == 3)
        if n == 2:
            t.mem[0xBDA7] = t.mem[0xBDA8] = 8
        t.call(start, **({'hl': 0xCD62} if n == 3 else {}))
        lib.tune_play(n)
        for f in range(12000):
            t.call(each)
            lib.sound_frame()
            if not compare(name, t, f):
                bad += 1
                break
            if not t.mem[on]:
                break
        print(name, 'tune:', f + 1, 'frames', '' if t.mem[on] else 'to its end', '' if lib.tune_playing() == bool(t.mem[on]) * n else 'OURS DID NOT END')
    r = random.Random(1)
    for room in (0, 1):
        t = Theirs(False)
        C.memset(regs, 0, 16)
        lib.sound_stop()
        t.call(0xB9BE)
        if room:
            t.mem[0xBDA7] = t.mem[0xBDA8] = 8
            t.call(0xBB79)
            lib.tune_play(2)
        for f in range(6000):
            if r.random() < .08:
                n = r.randrange(1, 18)
                t.call(0xB9E8, a=n)
                lib.sound(n)
            t.call(0xBA98)
            lib.sound_frame()
            if not compare('effects' + ' in a treasure room' * room, t, f):
                bad += 1
                break
        print('effects%s: %d frames' % (' in a treasure room' * room, f + 1))
    print('differences:', bad)
    sys.exit(bool(bad))


if __name__ == '__main__':
    main()
