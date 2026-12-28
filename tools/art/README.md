# The pictures

`all.sh` paints every picture and writes the palettes and the masks. It needs Pillow (`PYTHON` is the Python that has it) and the original in `original/`.

| File | What it does |
|---|---|
| `paint.py` | the monsters, characters, shots, things, walls and letters. `paint.py ghost things` paints only those groups |
| `screens.py` | the loading screen and the choice of character |
| `own.py` | the floor and the colours of the walls, which have nothing of the original. It writes `src/view/floor.inc` and `walls.inc` |

The PNGs go to `art/`, which git ignores: they have the shapes of the original. Git has the masks and palettes in `gfx/`.

## Colours

| Indexes | Palette | What |
|---|---|---|
| 1 to 15 | Layer 2 | walls: 1 to 8 the top, 9 to 15 the side, dark to light. The game loads one of 8 sets for each level |
| 16 to 23 | Layer 2 | the floor, also by level |
| 24 to 207 | Layer 2 | things: a ramp of 5 for each material |
| 16 for each kind | sprites | 1 the dark edge, three ramps of 4, two single colours. Index 0 of each 16 is transparent. 240 to 255 is a player with little health, and is in `sprites.c` |
| 208 to 223 | tilemap | letters, by their low 4 bits. The colours of the text are in `src/view/ramps.c` |
| all | Layer 2 | the loading screen and the choice, each its own |

## Rules

- The light comes from the top left. `Picture.light` gives 4 steps from the edges of the shape.
- A figure keeps the original's pixels. Lines inside it and the edge around it are dark, so that it stands out from the floor.
- A pattern of single dots is a tone in the original. It gets a plain colour here, never dots.
- A thing has the same materials in all its pictures, and the 24 pictures of a monster have the same colours at the same height.
- Food, cider and poison look alike in the original: poison and cider have the same colours here too, on purpose.
