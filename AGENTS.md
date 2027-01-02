# Gauntlet

A NEX program for the ZX Spectrum Next, written in C for z88dk with zsdcc. It uses
the framework at `lib/gitinit2gameshit` (the `sp_` functions).

## Where to read

- The framework's `README.md`, then `docs/tools.md` and `docs/getting-started.md`.
- One doc per library folder in the framework's `docs/`. Read a folder's doc
  before you call its functions: it gives each function's arguments, the MMU
  slots and registers it changes, the library functions it calls, and where it
  may be linked.

## How this project is built

- `Makefile` is the hand-written build. It includes `banks.mk`.
- `banks.mk` belongs to `sp.py`. Do not edit it; run `sp.py` to change it.
- `src/main.lst` lists the files compiled into main memory. Each bank has
  `src/<bank>/<bank>.lst`. Paths in a `.lst` are relative to the `.lst`.
  A line `@path.lst` takes in another list; `sp.py lib add` writes one for a
  library function with a list of its own (the framework's docs/tools.md).
- `make` builds `build/debug/Gauntlet.nex`. `make release` builds `build/release/Gauntlet.nex`,
  with zsdcc's slower, deeper register allocator search. Each type builds only
  what changed in its own folder: change type without `make clean`.

## Use sp.py, not hand edits

`sp.py` is `lib/gitinit2gameshit/tools/sp.py`. Run it from this directory.

- `sp.py bank add NAME NUMBER` makes a 16K bank and adds it to `banks.mk`.
  `sp.py bank add NAME PAGE --page` makes an 8K page instead.
- `sp.py bank list` shows main memory and the banks, with their files.
- `sp.py lib add FUNCTION BANK` adds a library function, and every library
  function it calls, to a list. `BANK` is a bank name, a bank number, a page
  name, or `main`. Read its warnings: they quote the doc rules about where the
  function may be linked.
- `sp.py core set VERSION` states the core version the project requires, for
  example 3.03.03. A framework folder that needs a newer core stops the build.
- `sp.py check` compiles every framework file.
- `sp.py size` lists the bytes that each bank and page uses and has free, after
  a build. With a bank or page name, or `main`, it lists what is in it.
- `sp.py trk compile SONG.spm --out FILE` compiles a song for the music player,
  the framework's `tracker` folder (`docs/tracker.md`).

Your own `.c` files go in the `.lst` of the bank, or of main memory, where they
belong. Code in a bank runs at 0xC000; call it from main memory with `sp_far16`
or `sp_far16_ptr`. Code in a page runs at 0xC000 too; call it with `sp_far8` or
`sp_far8_ptr` (see the framework's `docs/mem.md`).

## The original game

The program reads its graphics and data from the original files on the SD card.

**Nothing of the original goes into git, the NEX or a release zip**: no code, no
data, no picture made from it. `.gitignore` covers the original files and the
finished PNGs. Masks and palettes are tracked.

- `game.cfg` has the original files, their size and CRC32, the server, the
  start-up screen's text and colours, and the place of the loading screen.
  `tools/config.py` checks it and writes `src/config.h`.
- A `.z80` file is unpacked to RAM at start-up, from its `page` in `game.cfg` on.
  A place in it is a place in the unpacked memory, in every table, tool and call.
  `tools/originals.py` gives the tools those bytes.
- `src/spooge.h` has the memory plan, the results and the start-up.
- `src/disk/disk.h` is the interface for the game: load a group of pictures and
  its data, load a palette, find a picture, read any bytes of an original file.
- `gfx/pictures.json` has the tables of the pictures and the data.
  `tools/pack.py` writes `src/disk/pics.h` and `src/disk/regions.h` from it.
  `gfx/README.md` describes the tables, the masks and `tools/masks.py`.
- `gfx/own/` has data of our own, for `own_load`. `make` writes the numbers of its files in
  `src/disk/own.h`.
- `spooge.py lib add` of SPO/OGE adds library functions: the original's memory, `own_load`,
  file calls without the ROM, the original's time, a menu before the game and a text reader. SPO/OGE's `docs/library.md` describes
  them, and the tools `dis.py`, `z80.h` and `leaks.py`.
- `spooge.mk` has the build rules for all of these. The `Makefile` includes it.

Do not edit `src/config.h`, `src/disk/pics.h`, `src/disk/regions.h` or `src/disk/own.h`:
`make` writes them. A change to the tables can change the numbers in them.

The pages `boot` (40) and `disk` (41) run at 0xC000. Main memory calls them with
`sp_far8` and `sp_far8_ptr`, and a request or a file name for them is in main
memory. The start-up runs with interrupts off. `src/boot/net.lst` has the
network functions, and `make` leaves it out when no file has an `nbn_path`.

RAM from page 48 up is the game's. `gfx/pictures.json` gives out the pages that
the original's data and pictures use, and `game.cfg` those of a `.z80`.
`src/spooge.h` has the ones below.

## How the game works

`docs/map.md` describes the original: the file, the formats and the rules. `tools/map/` has its tools, `test/README.md` the tests, `tools/art/README.md` the pictures.

| Path | What it is | Where |
|---|---|---|
| `src/main.c` | the start, the loads, the loop of a level | main memory |
| `src/machine.c` | the interrupt, the keys, the windows, fast copies | main memory |
| `src/sound.c` | effects and tunes on the AY, from the original's data | main memory |
| `src/rules/state.c`, `places.c`, `chance.c` | the state, cells and places, random numbers | main memory |
| `src/rules/pass.c`, `players.c`, `monsters.c`, `shots.c` | the rules | bank `play`, 16 |
| `src/view/` | the map, the sprites, the panel and the messages | bank `view`, 17 |
| `src/front/front.c`, `src/rules/level.c` | title, pages, choices, scores, names; making a level | bank `front`, 18 |

`src/game.h` has the interfaces and the page plan.

### Memory

`src/game.h` has the pages of the program, `gfx/pictures.json` those of the original's bytes and of the finished pictures. The game needs 2 MB. No page has two users.

- 0x4000 to 0x57FF, the screen of the ULA, has the map, the monsters and the sound data. `rules.h` and `sound.c` have the addresses.
- 0x6000 to 0x7FFF is the tilemap. The interrupt maps the sprite lists there for a moment and puts it back.
- MMU0 and MMU1 are windows for data, `win_a` and `win_b`. The ROM is not there then: call `win_end` before any read from the card. After the start-up only the palettes come from the card, between levels.
- All 128 levels stay in RAM.

### Rules

- `src/rules/` changes the state and never draws. It has no hardware in it and compiles for the computer too. `player_t` has the bytes of the original in its order, and `test/rules/rules.py` has the places of all structs: change them together.
- A comment with the word fault marks a mistake of the original that is here on purpose. Keep it.
- The order of the calls of `chance` and `chance_r` is part of the rules: the test gives both programs the same numbers.
- `monster_went`, `player_was`, `shot_was` and `view_was` are for the picture only.
- The tables of the original are in `tables`, which `main.c` copies from the player's file. The code has no copy of them.

### Time

A pass of the rules is 4 ticks. `ticks` counts 50 in a second, also at 60 Hz, where the interrupt leaves out one frame in 6. In each pass the loop waits for the picture of the last pass to start, reads the keys, runs the rules, and makes the next picture. That must be ready 3 ticks later. When it is late, the last frame stays: `set_late` counts that.

### Picture

- Layer 2 is 320 x 256 and shows a window of 256 x 160. It is a ring of 20 x 16 cells. `cells_draw` draws the cells that differ from what is there, so new cells come in out of sight.
- `PAGE_STORE` has the cells of the level with the floor under them, by columns, as Layer 2 has them in this mode.
- `sprites_pass` makes 4 lists of 128 sprites, one for each frame of the pass. There are 2 sets of them, and the interrupt sends one list in each frame. Every entry is 5 bytes, also a hidden one: with another length, the rest of the list would shift.
- `slot` keeps the 128 pictures that were used last in the pattern RAM. A picture in use now or in the last pass is never replaced.
- With more than 128 things in view, the monsters at the end of the list take turns.
- Text is on the tilemap, in front of all. The words come from the original with `orig_get` and `text_orig`.

### z88dk

An index into an array of a 16K bank makes z80asm warn. The sites with `WORKAROUND(z88dk #3217)` go through a pointer.
