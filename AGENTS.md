# Neighbours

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
- `make` builds `build/debug/Neighbours.nex`. `make release` builds `build/release/Neighbours.nex`,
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
- `spooge.mk` has the build rules for all of these. The `Makefile` includes it.

Do not edit `src/config.h`, `src/disk/pics.h` or `src/disk/regions.h`: `make`
writes them. A change to the tables can change the numbers in them.

The pages `boot` (40) and `disk` (41) run at 0xC000. Main memory calls them with
`sp_far8` and `sp_far8_ptr`, and a request or a file name for them is in main
memory. The start-up runs with interrupts off. `src/boot/net.lst` has the
network functions, and `make` leaves it out when no file has an `nbn_path`.

RAM from page 48 up is the game's. `gfx/pictures.json` gives out the pages that
the original's data and pictures use, and `game.cfg` those of a `.z80`.
`src/spooge.h` has the ones below.

## How this game works

Read `docs/map.md` first: it has the rules of the original, and the names in the code are those of the map.

| Path | What it is |
|---|---|
| `src/main.c` | the order of the scenes, the menus, the scores, and the time |
| `src/rules/` | the rules, bank `rules` (16). `state.c` has their state in main memory, for the view too |
| `src/view/` | bank `view` (17): `view.c` the track, the sprites and the colours, `panel.c` what changes around the large TV, `text.c` characters and boxes on Layer 2 |
| `src/sys.c` | main memory: the interrupt, and the bytes of the original |
| `src/sound.c`, `src/keys.c` | main memory: the sound, the keys |
| `src/game.h` | the pages, and the calls between the parts |
| `src/bank.h` | the arrays at 0x2000, and arrays in a bank |
| `tools/map/` | the map: `items.py` writes `map.json` and `gfx/pictures.json`, `check.py` decodes it |
| `tools/art/` | the programs that paint. `look.py` has the colours. `all.sh` runs everything, from the map to the masks. `sheet.py` shows a group beside the original |

### The rules

`src/rules/` is portable C. It never draws, and needs only `orig8` and `track_load` from outside, so `test/rules/` compiles it on another computer and compares it with the original at every pass. All lists of gates, people and routes stay in the original's bytes, and the rules follow the addresses in them.

`race_pass` does one pass of the original. It returns `PASS_ASK`, and has done nothing, when the race waits for a key. `level_new` also runs the passes in which the view goes to the start.

The texts and the scores change in the original's bytes in RAM, with `orig_put`, as they do in the original.

### Time

`pass_time` says how long the original takes for a pass, in 1/256 of a frame of 1/50 second. `race` in `main.c` shows a picture in each video frame and lets that time go by. Everything goes from its last place to the new one in that time. The people and the rivals step only in some passes, so `walk_wait` says how many passes a step has.

A pass is made as soon as the one before it begins to show: the rules, then `view_pass`. `view_flip` lets it show when its time comes. The panel is drawn after the flip, before the rules go on.

### The picture

- **The tilemap has the track**, 40 x 32 tiles of 4 bits a pixel, behind a clip window: the glass of the large TV. It is a ring: `world_put` writes only the row or the column that comes into view, and the hardware scrolls. A tile of the original is 2 x 2 tiles. The map is at 0x4000, the tiles are at 0x4A00.
- **The colours of the tilemap** are groups of 16. Groups 0 to 3 have the same colours but for roofs and walls, and each house gets one of them. `look_make` finds the houses by the one tile that each has, and makes a byte for each cell with its group and its mirror bits. Index 3 of a group is the transparent one. The first three colours of each group are the road. `road_put` changes them for track 1.
- **Layer 2 has the room** with the TVs, the logo and the faces. The glass is transparent. The order is Layer 2, sprites, tilemap, so a message lies over the sprites. The room is wholly this game's own: `tools/art/screens.py` draws it, and it is packed in bank `view`.
- **The logo** is packed in the original. `logo_put` unpacks it and puts the mask `logo.zx7` over it. Its colours are at 128 to 159, and the same ones dark at 160 to 191, so one bit makes a column dark.
- **Sprites** have 256 colours. The people keep their patterns, 0 to 24. A rider has 4 patterns in one of 9 places, sent when the rider turns. `rider_slot` never changes a place that shows. The interrupt sends the attributes and the scroll, so both change together.
- **Palettes** stay in page 75, and `view_fade` makes them dark step by step.

`square_read` counts its columns and rows before its loops, for a reason that its comment gives. A test of the release build with `test/next/look.py` shows when a figure is cut wrongly.

### The sound

A note of a race goes in a queue. `sound_fill` turns it into a level for each video line, in a ring. The frame interrupt writes a frame of levels into the copper's list, and the copper writes one to the DAC at each line. The tune of the menu is on the first AY, one channel for each voice, and the interrupt keeps its time.

### Memory

MMU2 and MMU3 are windows. A function maps what it uses and does not put it back. `orig8` changes MMU3. The interrupt uses neither. After the start-up nothing is read from the card, so page 43 is in MMU1, where the ROM was: a call that needs the ROM or a file cannot work then. The pages are in `src/game.h`. The program needs 1 MB.

Put an array of a bank behind a pointer, with `BANK_ARRAY` or `BANK_TABLE` of `src/bank.h`, when the assembler warns of an integer range.
