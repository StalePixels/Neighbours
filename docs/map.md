# The original: Neighbours.dsk

The map of the disk, and the rules of the game. Addresses are those of the Spectrum's memory while the game runs. `tools/map/map.json` has every part with its place on the disk image, and `tools/map/check.py` decodes them all.

## The disk

An extended DSK image: tracks of 9 sectors of 512 bytes, a header of 256 bytes before each track, and a +3DOS disk with blocks of 1K. The first track is the system's. The directory is in blocks 0 and 1. Each file starts with a +3DOS header of 128 bytes.

| File | What |
|---|---|
| `DISK` | the loader in BASIC. It loads the screen, then `GAME`, then `MAP1234` to the screen memory, and starts at 55072 (0xD720) |
| `SCREEN` | the loading screen, 6912 bytes |
| `GAME` | code and data for 0x6978 to 0xFEFF |
| `MAP1234` | tracks 0, 1 and 2 for 0x4000 to 0x567F, and zeros after them |

Nothing is packed for the load or scrambled. `tools/map/orig.py` gives each address its place on the disk. A block that is in no file has an older version of the loader.

## The memory

| Address | What |
|---|---|
| 0x6A00 | track 3 |
| 0x718D | the rivals, the fall, and the faces from 0x7FE5 |
| 0x8305 | the colours of the race's screen |
| 0x8605 to 0x8A11 | the tune of the menu |
| 0x8A12 | 31 objects of 16 bytes |
| 0x8D14 | the logo, packed |
| 0x9080 | people, things to take, and a car that no level has |
| 0x9980 | the player |
| 0xAB80 | the track of the race |
| 0xB300 | the tiles |
| 0xBE98 | the characters |
| 0xC300 | the picture of the view, made for each pass |
| 0xD720 to 0xFBC1 | code, with its tables and its state between the routines |

## The pictures

All have one bit for each pixel, rows from the top. Those that move are XORed over the picture. Each is there again, moved by some pixels to the right.

| Address | Size | How many |
|---|---|---|
| 0x718D | 24 x 24 | 3 rivals of 8 ways, each at 0 and 4 pixels: a bicycle, a cart, a tricycle |
| 0x7F0D | 24 x 24 | 3 of the fall |
| 0x7FE5 | 40 x 32 | 4 faces of rivals, and the player's |
| 0xC260 | 40 x 32 | the sign for no face |
| 0x9080 | 16 x 24 | boy, lady, man, kangaroo, dog: 2 steps each, at 0 and 4 pixels. The posts of the gates, a puddle, 4 things to take, "100", 4 parts of a car |
| 0x9980 | 24 x 24 | the player in 8 ways, at 0 to 7 pixels |
| 0xB300 | 16 x 16 | 92 tiles |
| 0xBE98 | 8 x 8 | 121 characters. Those from 0x20 on have their ASCII codes |

The 8 ways go clockwise from up.

The logo is 192 x 40 pixels, packed as the texts are.

## The texts

A string has the address of its place on the screen, then that of its colours. Then come parts. A number n below 128 has n + 1 characters after it. A number n above 128 has one character that comes 257 - n times. 128, n starts a part that comes n times, up to the next 128. 128, 128 is the end. The characters of the menus are printed twice as high.

## A track

64 x 30 tiles of 16 x 16 pixels, one byte each, 1024 x 480 pixels. Track n is for levels 2n and 2n + 1. The second of the two goes the other way round.

| Tile | What |
|---|---|
| 0 to 2 | a post of a gate |
| 3 to 5 | the same post when the gate is done. A new lap puts 0 to 2 back |
| 6 to 0x1A | free |
| from 0x1B | solid |

## The levels

`0xDAC1` has 8 addresses. Each leads to 8 words and 5 bytes, which the original writes into its own code:

| Entry | What |
|---|---|
| word 0, 1 | the list of gates |
| 2 | where the rivals start: x, y and route for each of 4 |
| 3 | which routine reads the gates: 0xEF69 forward, 0xEEC1 from the end |
| 4 | the list of things to take |
| 5 | the list of people |
| 6, 7 | the pace after the first lap |
| byte 0 | passes until the view is at the start, plus 1 |
| 1 | passes of the player's walk to the start, plus 1 |
| 2 | not 0: the rivals read their routes from the end |
| 3 | the first direction of the rivals, times 2 |
| 4 | the picture of a post that is done |

**Gates** are pairs of x and y in tiles. Below 64, x is that of two posts beside each other, 2 tiles apart. With 64 added to x, the posts stand one above the other, 2 tiles apart, or 3 tiles when y has 64 added too. The pair 0, 0 and then 0xFF end a lap, and a word says where the next lap starts. From the end it is the other way round.

**People and things** are x, y and picture. 50 more in y means that they stand, and 100 more that they walk across. The others walk up and down. The list of people has 20, and the choice in the menu takes the first 4, 10 or 20. A list of things has 4.

**Routes** are bytes. The low half is the direction plus 1, from up, clockwise, and 9 is to stand. The high half times 4 is the number of steps. A direction is a step of 4 pixels, from the table at 0xF049. Entry 10 goes up by 2 pixels, for the "100". 0xFF and a word is the end of a lap and the next address. A low half of 0 leads on in the same way, with no lap. 0x0D ends a thing that was taken: it goes to 0, 0 and stands there.

**Pace** is a list of passes, 1 where people and rivals step and 0 where they do not. 0xFF starts it again. It is 0xF23C for the first lap, and the level's own after that.

## A pass

The original has no clock. A pass takes as long as its work: about 36 ms, or 49 ms when the view scrolls, and up to 70 ms with a diagonal scroll. A tone takes about 15 ms more. `pass_time` in `src/rules/rules.c` has a formula for it.

1. Draw everything, and show the view: 176 x 128 pixels from 16, 16 of the view.
2. Play one tone of the tune that is on.
3. The gate.
4. Every 50 passes the energy loses 4, with a tune. The first time it is after 255.
5. The energy goes one step.
6. People and rivals walk, by the pace.
7. The player against people and things.
8. The view scrolls.
9. The player moves, against the track.
10. The keys.

### The player

The place in the view goes from 14 to 176 across and from 14 to 128 down. Four speeds, one for each side, are added to it in each pass, first left, then right, then up, then down.

- **Keys.** Every 5th pass with a direction key, or every 2nd with the fast board, the speed to that side goes up by 1. It goes to 2, and with the fifth key to 4.
- **Slower.** Every 8th pass, or every 19th with the fast board, each speed goes down by 1.
- **Solid.** The point 12 to the right and 16 below the player's corner must not be on a solid tile. A post is solid only in its middle, from 8, 4 to 13, 11. When the next place is solid, the player stays, and the speeds of the two sides change over. It costs 4 of the energy.

### The view

When the player comes near an edge of the view, it scrolls 4 pixels in each of 4 passes, and the player moves back by as much. It goes on until the player is well inside:

| Edge | Starts at | Goes on until |
|---|---|---|
| right | 130 | 80 |
| left | 62 | 110 |
| bottom | 90 | 48 |
| top | 30 | 72 |

At a corner of the track, a diagonal scroll goes on along one edge.

### Gates and laps

Between two posts beside each other, the player's corner plus 8 is right of the first post and at most 8 right of the second, and the corner is at most 8 above the line. For two posts one above the other, it is the same with the two sides changed. A gate gives 120 points. The gates must come in their order. After the last one a lap is over.

A race has 3 laps. The place in the race is 1 plus the number of rivals who have no more laps to go than the player.

A rival who ends a lap shows on the next free small TV for 50 passes. Whoever ends the race stays there. The game is over when as many rivals as were chosen have ended, or when the third TV has a face. When the player ends the race before that, the next level starts, and after level 7 comes level 0.

### Energy

It starts at 192. The logo shows it: a column of 40 pixels changes for each step.

| What | Steps |
|---|---|
| a solid tile | -4 |
| a person or an animal | -32 |
| a thing to take | +64, and 100 points |
| every 50 passes | -4, added to what is still to come |

A step takes a pass. While steps are left, a new hit has no effect. It does not go above 191 again. At 1 the player falls, for 40 passes, and the game is over.

A person or a thing touches the player when both corners are less than 8 apart, or 8 to the right or below. The first in the list counts. While the player is in the way of a person, the border changes its colour.

### The start

The view scrolls to the start while the player runs to the right, and the original says that the player must wait. Then the player walks down to the start and turns. A key starts the race. For 50 passes the player blinks and touches nobody.

The four rivals are 3 kinds, one after the other from a random one. The fourth has the picture of the first.

## Sound

A tone is 20 cycles of the speaker. Half a cycle takes 13 T-states for each unit of its period, and 22 more.

| Address | When |
|---|---|
| 0xDD10 | a gate |
| 0xDD19 | a thing taken |
| 0xDD30 | the energy goes down by itself |
| 0xD957 | the end of a race, each tone 10 times |

A tune plays one tone in each pass. A new one stops the one before it.

The tune of the menu has two voices, at 0x870E and 0x8890. A step takes 541831 T-states. A byte plus 12 is the place of its period in the table at 0x86D9, and a period of 1 is a rest. A cycle takes 192 T-states for each unit of the period. 0x40 is the end, and the tune starts again at the second byte.

## The menus

Three questions come before a game: the board, how many people, and how many rivals. The table has 6 scores with names of 4 letters. The controls enter a name: up and down change the letter, the fifth key takes it, left goes back. A new score takes its place also when it is equal to an old one.

The keys at the start are 1 to 5: left, right, down, up, faster. The other choice is 6 to 0, in the order of a Sinclair joystick. All five can be set.

## Faults of the original

- The high score in the panel is 0 until somebody is better than the first in the table.
- The third place ends the game, also when the player gets it.
- A person who is hit costs nothing while the energy still moves for something else.
