# Tests

They need Python 3.10 or later with the packages `z80` and `Pillow`, clang (or `CC`), and the original in `original/`. Those in `next/` and `boot/` also need an emulator.

| Test | What it does |
|---|---|
| `rules/rules.py [RUNS] [PASSES] [FIRST]` | plays the original's own code on a Z80 in Python beside `src/rules/` on this computer, with the same levels, keys and random numbers. The whole state must be the same after every pass |
| `sound/sounds.py` | the three tunes to their ends and effects at random times: the registers of the AY after each frame, the original's players against `src/sound.c` |
| `next/lockstep.py [LEVEL] [PASSES] [SEED]` | the rules in the NEX against the same C code on this computer. It finds faults of the compiler and checks the assembly |
| `next/pictures.py` | the patterns of all sprites in RAM and in the sprite hardware, against `art/` |
| `next/sprites.py [MAP ...]` | crowded maps: each monster in view has its sprite, at its place, with its picture. It also gives the longest time that a pass took: it must stay under 60 ms |
| `next/ay.py` | the title tune on the AY of the Next, against the original's player |
| `next/scene.py FOLDER MAP [SEED] [FRAME ...]` | plays a map by itself and takes pictures, to look at. The first lines of `scene.lua` list what it can set: a treasure room, 60 Hz, any variable at any frame |
| `boot/boot.scn` | the start-up shows the loading screen. For `run.py` of pinesy-harness, with `GAUNTLET` the full path of the project |
| `boot/download.scn` | the same with no original on the card: the start-up downloads it. At real speed |

The tests in `next/` need these variables, and name the one that is missing:

| Variable | What |
|---|---|
| `PINESY` | the emulator: MAME's `tbblue`, with `--` before its options when its name has `pinesy` in it |
| `PINESY_HARNESS` | the folder of pinesy-harness, which makes the card images |
| `PINESY_HARNESS_IMAGES` | a folder for card images, outside the project |
| `GAUNTLET_NEX` | the NEX. Without it, the release build. The link map is in `tmp/` beside it |

Each run has its own card, so many can run at the same time. After a change in `src/rules/`, run `rules.py` with some 30 runs, then `lockstep.py`. After a change in `src/view/`, run `sprites.py`.
