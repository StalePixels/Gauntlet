"""Pictures of play on a map: python test/next/scene.py FOLDER MAP [SEED] [FRAME ...]

FOLDER gets the snapshots of MAME, 720 x 288: show them at twice their height.
machine.py has the variables that it needs. TOUGH=0, ROOM=1 and POKES: see scene.lua."""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(HERE, '..', 'rules'))
sys.dont_write_bytecode = True
import machine                                                      # noqa: E402
import rules                                                        # noqa: E402

folder, level = os.path.abspath(sys.argv[1]), int(sys.argv[2])
seed = int(sys.argv[3]) if len(sys.argv) > 3 else 1
at = [int(v) for v in sys.argv[4:]] or [2700, 2900, 3100, 3300]
os.makedirs(folder, exist_ok=True)
os.environ['GAUNTLET_SNAPS'] = folder
print(machine.run(os.path.join(HERE, 'scene.lua'), max(at) // 50 + 14, SCENE=level, SEED=seed, AT=' '.join(map(str, at)), TOUGH=int(os.environ.get('TOUGH', 1)),
                  ROOM=int(os.environ.get('ROOM', 0)), POKES=os.environ.get('POKES', ''), HZ=int(os.environ.get('HZ', 50)), FIRST=rules.World.first_map.offset,
                  ROOM_AT=rules.World.treasure_in.offset))
