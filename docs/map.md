# The original: Gauntlet, US Gold / Gremlin Graphics, on disk

The file is `Gauntlet.dsk`, 174848 bytes, CRC32 `30F6477A`. This page says where each thing is in it, and how the game works. `tools/map/map.json` lists every item with its place in the file. `tools/map/check.py` decodes them all.

Numbers with `0x` are hexadecimal. Addresses are those of the running game, unless the text says otherwise.

## The disk

An extended DSK with 40 tracks. Track 0 has 9 sectors of 512 bytes. Tracks 1 to 39 have 8, in order in the file, each track after a header of 256 bytes. The data of track `t` starts at offset 5376 + 4352 × (`t` - 1), and that of track 0 at 512.

| Tracks | What |
|---|---|
| 0 | the boot sector, at offset 512. The rest is empty |
| 1 to 16 | 128 levels, one sector each |
| 0x11 to 0x19 | the game |
| 0x1A to 0x1F | the title, the credits, the controls, the choice of character |
| 0x20 to 0x27 | the Amstrad CPC version. The Spectrum never reads it |

The +3 loads the boot sector at 0xFE00 and starts it at 0xFE10. It loads tracks 0x1A to 0x1F to 0x8600 and calls 0xC1F2, the front end. When that returns, it loads tracks 0x11 to 0x19 to 0x6000, moves 0x8800 bytes from 0x6001 up to 0x73DB, and jumps to 0x8400. Nothing is packed or scrambled.

The start of the game at 0xBDAA moves blocks to their final places. `tools/map/memory.py` has the moves, in order. The main ones, from the address after the load:

| From | To | What |
|---|---|---|
| 0xC000 | 0x5F00 | four characters, 0x420 bytes each. Those of the two players then go to 0x5F00 and 0x6320 |
| 0xD080 | 0xE000 | things, monsters, walls |
| 0xEFF4 | 0xBE32 | large digits |
| 0xF1C2 | 0xD080, 0xD180 ... 0xD780 | shots, in the gaps of a screen buffer |
| 0xF642 | 0x6A00 and 0x6740 | the two tunes on the AY, the player of the beeper tunes |

The front end leaves its choices at the top of memory: 0xFFFF and 0xFFFE the characters of players 1 and 2, 0xFFFD is 1 when there is an AY chip, 0xFFFC and 0xFFFB the controls.

The rest of track 0x19 is zeros, and one line of spaces in track 0x1E has no use. Those are the only bytes in no item of the map.

## Pictures

| What | Format |
|---|---|
| The loading screen | a Spectrum screen at 0x8600 in the front end |
| The menu picture | a Spectrum screen at 0xA500 in the front end. The choice of character is in it |
| Pictures of 16 x 16 | 33 bytes: an attribute, then 16 rows of 2 bytes, left to right. Set bits are ink |
| Large digits | the same, 14 of them at 0xBE32: 0 to 9, then the letters L, E, V and a colon |
| Shots | 0xD080, 32 groups of 4 for the places in a cell of 8, 34 bytes each: two attributes and 8 rows of two characters |
| Fonts | 8 bytes a character: 0x77B0 for the game, from the space, and 0xA100 in the front end. The game's font goes on after `Z` with pieces of the logo and of two names |

The table at 0x7B00 has the address of each picture of 16 x 16, from number 1.

| Number | What |
|---|---|
| 0x01 to 0x10 | walls, by the sides that join another wall: 1 up, 2 right, 4 down, 8 left. 0x10 joins none |
| 0x11, 0x12 | doors: across, down |
| 0x13 to 0x18 | treasure, cider, food, potion, a potion that shots do not break, invisibility |
| 0x19 to 0x1E | six powers: armour, pickup, magic, shot power, shot speed, fight |
| 0x1F | key |
| 0x20 to 0x2E | generators: the bones of the ghosts, then four kinds of house that look the same. 3 strengths each |
| 0x2F, 0x30 | trap, transporter. Both have 3 pictures, which change every second pass |
| 0x31, 0x32 | poison, a bag of keys |
| 0x33 to 0x35 | a wall that shots break, in 3 states |
| 0x36 to 0x38 | exit, exit to 4, exit to 8 |
| 0x40 to 0xCF | monsters, 24 each: ghost, grunt, demon, lobber, sorcerer, Death. 3 steps of 8 directions, from up, clockwise |
| 0xD0 to 0xE7, 0xE8 to 0xFF | the two players: 3 steps of 8 directions |

A character has 8 more pictures, a turn on the exit. Six pictures at 0xF45E are the way a player appears.

There are 5 sets of 16 walls from 0xF524, 0x210 bytes each, first the wall that joins none. A level names its set and one of 8 pairs of colours at 0x7D9C.

## A level

512 bytes. Level `n` is sector (`n` - 1) mod 8 of track (`n` - 1) / 8 + 1. The map has 32 x 32 cells and joins at its edges.

| Byte | What |
|---|---|
| 0 | the length, low byte |
| 1 | bit 0 shots hurt the other player, bit 1 they stun him, bit 2 only one exit is real, bits 3 to 5 the set of walls, bit 6 the map joins in y, bit 7 in x |
| 2 | bits 3 to 5 the colours, bit 6 the side of the disk (always 0), bit 7 add 256 to the length |
| 3 | the length of the lines |
| 4 ... | the lines, then the things |

**Lines** draw walls, doors and exits. A byte has a kind in its top 3 bits and a number in the others. Two bytes of the same kind are a place: x, then y. Any other byte is a line from there: the top 3 bits are the direction, from up, clockwise, and the number is the length less 1. The kind of the place says what is drawn: 0xE0 a wall, 0xC0 a wall that a trap takes away, 0x80 and 0x40 doors, 0x20 and 0x00 exits. A line of doors takes the way of the door from the direction of the line. Four bytes at 0x7DB4 add the walls at the edges; the last is left out when the map joins in x.

**Things** fill the map from its top left. A byte from 0x80 up skips (byte & 0x7F) + 1 cells. A byte below 0x13 puts the last thing (byte + 1) times more. 0x3F is the start. 0x40 up is a monster: bits 3 to 5 the kind, bits 0 and 1 the strength. Any other byte goes in the cell.

`tools/map/level.py` decodes all of them.

## Which level

- Levels 1 to 7 come in order. An exit "to 4" or "to 8" goes there.
- From level 8 on, the map is one of 8 to 116 by chance, not one of the last 16. Two random bits mirror it in x and in y. Map 117 is never used.
- When level 8 comes and the last game got past it, the first map is the last one of that game.
- From level 8 on, a treasure room comes after 3 to 6 levels (2 to 5 for the first): maps 118 to 128, with a clock of 20 to 30.
- From level 8 on, the game hides a power in a level: when a random byte is not below 0xB4 + level, or half of that in a treasure room. It also adds 1 to 4 + level / 12 things, at most 14: poison when a random byte is below 0x19 + level / 2, else cider or food, 3 to 1. **Fault:** these limits are worked out after the map is made, so a level has those of the level before it, also across games.

## Time

The main loop waits for the interrupt and takes 4 frames for a pass, 12.5 passes in a second. All rules count passes. These count frames: health goes down by 1 in 64, and the monsters step in 7.

## Places

A place is 0 to 127 in x and y, 4 to a cell, so 1 is 4 pixels. The view is 64 x 40 places, 16 x 10 cells. It moves by 2 in a pass, towards the middle between the players, and stops at the edge of a map that does not join. The players cannot be more than 0x3C apart in x, or 0x24 in y.

## The pass

In this order: doors that open, the players, the view, the monsters, the shots, the clock of a treasure room, the panel, the quiet time, the exits, monsters that are far away, the generators, deaths, messages. `src/rules/pass.c` has the same order, and the rest of `src/rules/` follows these notes.

### Players

- 2000 health at the start. All numbers are BCD.
- A step is 2 places. A player who holds fire stands still and shoots. Up and down come before left and right.
- Fire while dead joins again, beside the other player, when there is a free cell.
- A player who stands still is pushed by the other one.
- Keys and potions together: 10, or 15 with the pickup power.
- The panel shows one change in a pass. Until it did, the same thing cannot change again: two keys in one pass are not possible.
- Food and cider give 100 health. Treasure, food, potions, keys and powers give 100 points.
- Poison takes a power, by chance. Without one, it takes a potion and 99 health.
- Invisibility lasts 140 odd passes, and the monsters then walk by chance.
- A player with no health leaves his keys as a bag, one key as a key, and with none, a generator of ghosts.

The tables, all by the character:

| Address | What |
|---|---|
| 0x7D1C | potions: damage to generators, ghosts, other monsters. By bits 4 and 5 of the stats, one line more with the magic power |
| 0x7D34 | damage from a touch: ghosts of strength 1 to 3, others of strength 1 to 3. By bits 6 and 7, two lines more with armour |
| 0x7D64 | damage of a shot: to monsters, to generators. By bits 0 and 1, two lines more with shot power |
| 0x7D70 | damage by hand to generators. By bits 2 and 3, two lines more with fight power |

The stats of the four characters are at 0xBED6, each after the number of its picture. For shots at monsters and hits at generators, an odd number counts more on every second pass.

### Monsters

4 bytes each at 0x5C00: x, y, look, flags. Look has the kind in bits 5 to 7, the strength in 3 and 4, the direction in 0 to 2. A monster that goes is replaced by the last one in the list.

- Only monsters in the view think and move, each on every second pass. Death moves on two passes and rests on two.
- With a chance of one half, a monster turns to the nearest player it can see. When something was in its way, it goes around, by the table at 0x8460.
- A ghost hits once and is gone. Others hit when they are not in the middle of a hit. Death takes 4 in each pass, 200 from each player.
- A demon fires when a player is within 2 places of its line. **Fault:** it does not look which way it faces, and only the first demon of each direction fires.
- A lobber throws a rock over walls, 7 times in 128, and walks away from a player who is near.
- A sorcerer goes in and out of sight. Shots pass him then.
- Something above the top edge does not count when the game looks for monsters near it: a **fault** at the join of the map.

### Generators

Each generator in the view makes a monster when a random byte is below 0x32 + level / 2 - (monsters / 8). The low 3 bits of the same byte are the direction, and the cell there must be free. At most 192 monsters. The strength is that of the generator.

### Shots

One for each player and 16 of the monsters. A shot takes 2 steps of 2 places in a pass, 3 with shot speed. A shot at a ghost gives 10 points, at others 5, at Death 1 and then the next potion gives 1000 to 8000. A potion that is hit works with a strength of 1. **Fault:** it also turns the monsters, because it takes 1 from the byte that has their direction. **Fault:** the fire of a demon that hits a generator adds 10 to a byte of another shot.

### Quiet time

When nobody hits, shoots or takes for 23 × 64 frames, all doors and keys go. After 140 × 64 frames more, all walls are exits.

### Transporters

They take a player to the nearest other one in the view, by chance when two are as near, to a free cell beside it, clockwise from where he looks.

### Random numbers

0xB532 takes a number of 16 bits, `n - 1` less its own bytes, and subtracts the R register. So they depend on the exact time, and the new game has its own.

## Sound

Port 0xFFFD and 0xBFFD. There are three channels for effects. The table at 0x73DA has an offset from itself for each of 18 effects. An effect has 2 bytes for each frame: volume in the top half and the noise period / 2 in the low half, then the tone, as (byte + 1) × 4. A noise of 0 is off. A tone of 0xFF is a period of 0; the mixer never switches a tone off. A 0 ends it; the end of effect 10 is the space of the font after it. The first byte of the table is not moved with the rest: the byte that was loaded to 0x73DA is there, which is that of 0x87B4. An effect goes to the channel that had it last, else to a free one, else to the one that has run longest.

| Number | When |
|---|---|
| 0, 1 | a ghost hits, by chance one of the two |
| 2 | Death |
| 3 | a player appears |
| 4 | a shot, invisibility |
| 5 | a potion |
| 6 | exit |
| 7 | key |
| 8 | a shot hits a player |
| 9 | trap |
| 10 | a monster hits |
| 11 | transporter |
| 12 | a rock |
| 13 | no potion, no room |
| 14 | a door |
| 15 | a player dies |
| 16 | all walls are exits, a message |
| 17 | something taken |

**Tunes.** The front end has one from 0xCD62, with a player of its own at 0xC93A. The game has two, with three voices each: at the start of a level (0x6C82, 0x6CA0, 0x6CBC) and in a treasure room (0x6B0E, 0x6B18, 0x6B46). A voice is pairs of bytes: a note (bit 7 set) with its length, or a command. The notes are at 0x6A4E, the volume shapes at 0x6A00.

| Command | What |
|---|---|
| 0x00 n | a rest |
| 0x02 n | the volume shape n / 16 |
| 0x10 n | back to the mark, n times |
| 0x11 | the mark |
| 0x19 n | a long rest of n - 1 times 256 |
| 0x1B n | the volume, louder or softer by n |
| 0x1D | one step faster |
| 0x1E | the end |

With no AY chip, the game uses the beeper. The Next has an AY, so the new game does not.

## The front end

The title with the tune, the credits, a menu for one or two players, the choice of character with a glove, the controls for each player, then the game. Each page is 24 lines of 32 characters and an attribute for the line. A key goes on.

The controls are Sinclair, Kempston, Protek (cursor keys) and Keyboard. Magic is CAPS SHIFT for player 1 and SPACE for player 2. P stops the game. The original's text says that it does not in a treasure room, but its code has no such test.

Between games, the best ten of each character show in turn, each with three letters and a score. A new one is entered with the joystick.
