"""The title tune on the AY of the Next, frame by frame, against the original's
own player: python test/next/ay.py. machine.py has the variables it needs."""
import os
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(HERE, '..', 'sound'))
sys.dont_write_bytecode = True
import machine                                                      # noqa: E402
import sounds                                                       # noqa: E402

t = sounds.Theirs(True)
t.call(0xC93A, hl=0xCD62)
want = []
while t.mem[0xC933]:
    t.call(0xC993)
    want.append(bytes(t.regs[:6] + t.regs[8:11]))
with tempfile.TemporaryDirectory() as d:
    log = os.path.join(d, 'log')
    out = machine.run(os.path.join(HERE, 'ay.lua'), 45, LOG=log)
    data = open(log, 'rb').read() if os.path.exists(log) else b''
have = [data[n:n + 6] + data[n + 8:n + 11] for n in range(0, len(data) - 10, 11)]
start = next((n for n in range(len(have)) if have[n:n + 20] == want[:20]), None)
if os.environ.get('SHOW'):
    print(out[-300:], [h.hex() for h in have[:6]], [w.hex() for w in want[:4]])
if start is None:
    sys.exit('the tune did not start: %d frames\n%s' % (len(have), out[-400:]))
same = next((n for n in range(len(want)) if have[start + n] != want[n]), len(want))
print('title tune: %d frames of %d equal' % (same, len(want)))
sys.exit(same != len(want))
