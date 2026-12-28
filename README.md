# Gauntlet Enhancer

A mod for the ZX Spectrum Next of the Spectrum game Gauntlet, by Gremlin Graphics for US Gold, with 256-colour pictures. The game plays as the original does, for one or two players, and everything moves smoothly. Its start-up is that of [SPO/OGE](https://github.com/StalePixels/SPOOGE). It needs a Next with 2 MB of RAM.

<img src="docs/screenshots/title.png" width="256" height="192" alt="The loading screen"> <img src="docs/screenshots/demons.png" width="256" height="192" alt="The Valkyrie and the Elf fight demons near an exit"> <img src="docs/screenshots/ghosts.png" width="256" height="192" alt="Ghosts and grunts come out of their generators">

## Get the game

The game is on SPUN, the Next's package manager: [Gauntlet Enhancer](https://spun.nextbestnetwork.com/catalogue/g9jt82). On a Next with SPUN:

```
.spun get g9jt82
```

Or download the [zip](https://spun.nextbestnetwork.com/catalogue/g9jt82/download) and copy its files to a folder on the SD card. The game's page is [www.stalepixels.com/dev/spooge/gauntlet](https://www.stalepixels.com/dev/spooge/gauntlet/).

## Start it

Open `Gauntlet.nex` in the NextZXOS Browser. The first run downloads the original disk image through the Next's WiFi and saves it as `Gauntlet.dsk`, beside the NEX. Later runs need no network. You can also put the file there yourself: the Spectrum +3 disk, 174848 bytes, CRC32 `30F6477A`. The program checks its size and its CRC32 at each start, and never writes over a file that is on the card.

The loading screen stays while its tune plays. SPACE goes on. In the menus, the cursor keys move and SPACE chooses: one or two players, a character for each, and the controls.

## Controls

| | Player 1 | Player 2 |
|---|---|---|
| Sinclair | 6 left, 7 right, 8 down, 9 up, 0 fire | 1 left, 2 right, 3 down, 4 up, 5 fire |
| Kempston | the joystick | the joystick |
| Protek | 5 left, 6 down, 7 up, 8 right, 0 fire | the same |
| Keyboard | S left, D right, Q down, 1 up, Z fire | K left, L right, I down, 8 up, M fire |
| Magic | CAPS SHIFT | SPACE |

P stops the game. Press it again to go on. A player who is not in the game joins with fire, at any time.

## How to play

- Hold fire and a direction to shoot. You stand still while you do.
- Generators make monsters until you destroy them.
- Magic uses a potion on everything in view. It is the only thing that stops Death.
- Health goes down with time. Food gives 100.
- When nobody finds a way for long, all doors open. Later, all walls become exits.
- To enter a name for the best scores, use your directions, and then Magic.

## Build

You need Docker, with the image `z88dk/z88dk:latest`, git and Python 3.9 or later. After a clone, get the framework:

```
git submodule update --init
```

`make` builds `build/debug/Gauntlet.nex` and `make release` builds `build/release/Gauntlet.nex`. The build does not need the original disk image. The tools for the pictures do, in `original/`, and they need Pillow.

`AGENTS.md` explains the engine, `docs/map.md` the original, `tools/art/README.md` the pictures, and `test/README.md` the tests.

## Licence

The framework in the program, Git Init to Games Hit, is Copyright (c) 2026 Xalior/Stale Pixels, under the [MIT licence](https://github.com/StalePixels/gitinit2gameshit/blob/main/LICENSE).
