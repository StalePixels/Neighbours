# Neighbours Enhancer

The skateboard race from Impulze, 1991, as a program of its own for the ZX Spectrum Next. It is the same game, with the same rules, speed and controls. The pictures have 256 colours, the streets scroll by pixels, everything that moves is a hardware sprite, and each video frame shows a new picture.

Its start-up is that of [SPO/OGE](https://github.com/StalePixels/SPOOGE).

<img src="docs/screenshots/menu.png" width="256" height="192" alt="The menu, over the street"> <img src="docs/screenshots/street.png" width="256" height="192" alt="The player in the street between two rivals"> <img src="docs/screenshots/field.png" width="256" height="192" alt="Rivals and people at the edge of a field">

## Get the game

The game is on SPUN, the Next's package manager: [Neighbours Enhancer](https://spun.nextbestnetwork.com/catalogue/gs88x0). On a Next with SPUN:

```
.spun get gs88x0
```

Or download the [zip](https://spun.nextbestnetwork.com/catalogue/gs88x0/download) and copy its files to a folder on the SD card. The game's page is [www.stalepixels.com/dev/spooge/neighbours](https://www.stalepixels.com/dev/spooge/neighbours/).

You need the original game as `Neighbours.dsk`. The program reads its tracks, texts, pictures and tunes from that file, and has none of them itself. You must own the original or be allowed to use it.

## Play

Put `Neighbours.nex` in a folder on the SD card and start it from the NextZXOS Browser. If `Neighbours.dsk` is not in the same folder, the program downloads it once, over WiFi.

You are on a skateboard, against up to four rivals on bicycles and carts. Ride between the two posts of each gate, in their order, for three laps. A gate that is done turns green, and gives 120 points. End the race before the rivals do, and the next one starts. There are four tracks, each in both directions.

The logo at the bottom is your energy. It goes down with time, and faster when you ride into walls, people or animals. Take what lies on the road to get some back. When the logo is dark, the game is over.

The small TVs show who has finished, and for a moment a rival who ends a lap. The map shows your place and your lap.

| | Keyboard | Sinclair |
|---|---|---|
| Left, right | 1, 2 | 6, 7 |
| Down, up | 3, 4 | 8, 9 |
| Faster | 5 | 0 |

In the menu, 1 and 3 choose between the two, and a joystick works with either. 2 sets keys of your own. 4 shows the high scores, and 0 starts. Before a game you choose the board, how many people are on the streets, and how many rivals you have.

For a high score, change a letter of your name with up and down, and take it with the key for faster.

## Build

You need Docker, git, make and Python 3.9 or later. After a clone, get the framework:

```
git submodule update --init
```

```
make            build/debug/Neighbours.nex
make release    build/release/Neighbours.nex
```

`make -j4 release` is faster. The build does not need the original. The tools for the pictures and the tests do: put `Neighbours.dsk` in `original/`.

- [AGENTS.md](AGENTS.md): how the program works.
- [docs/map.md](docs/map.md): where everything is in the original, and its rules.
- [gfx/README.md](gfx/README.md): the pictures and their masks.
- [test/README.md](test/README.md): the tests.

## Licence

The framework in the program, Git Init to Games Hit, is Copyright (c) 2026 Xalior/Stale Pixels, under the [MIT licence](https://github.com/StalePixels/gitinit2gameshit/blob/main/LICENSE).
