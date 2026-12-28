"""Runs single routines of the original on a Z80, on this computer.

Needs the Python package z80. The memory is that of memory.py, so nothing of the
original is in this file.
"""
import z80

import memory

STOP = 0x5AF0                       # a place in the attributes: the return address


class Original:
    def __init__(self, one=0, two=1, sound=1):
        self.m = memory.load(one=one, two=two)[1]
        self.z = z80.Z80Machine()
        self.z.set_memory_block(0, bytes(self.m.data))
        self.mem = self.z.memory
        self.mem[0xFFFF], self.mem[0xFFFE], self.mem[0xFFFD] = one, two, sound
        self.z.set_input_callback(lambda port: 0xFF)
        self.z.set_output_callback(lambda port, v: None)
        self.mem[0xDADA:0xDADD] = bytes((0xC3, 0xCA, 0xA2))
        self.z.iy, self.z.sp = 0x847F, 0xFFFB
        self.z.set_breakpoint(STOP)
        self.hooks = {}

    def hook(self, at, what):
        """Runs what(z) in place of the code at an address. What it returns is
        the next PC; None is a RET."""
        self.hooks[at] = what
        self.z.set_breakpoint(at)

    def call(self, at, limit=40_000_000, **reg):
        """Calls a routine and returns the T-states that it took."""
        z = self.z
        for k, v in reg.items():
            setattr(z, k, v)
        sp = z.sp = z.sp - 2 & 0xFFFF
        self.mem[sp:sp + 2] = STOP.to_bytes(2, 'little')
        z.pc, z.halted, t = at, False, 0
        while z.pc != STOP:
            if z.pc in self.hooks:
                to = self.hooks[z.pc](z)
                if to is None:
                    to = self.mem[z.sp] | self.mem[z.sp + 1] << 8
                    z.sp += 2
                z.pc = to
                continue
            z.ticks_to_stop = 100000
            z.run()
            t += 100000 - z.ticks_to_stop
            if t > limit:
                raise RuntimeError('no return from %04x, at %04x' % (at, z.pc))
        return t
