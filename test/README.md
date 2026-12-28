# Tests

They compare the program with the original, and read the memory of the running program. The original must be in `original/`. `NB_HARNESS` is the folder of pinesy-harness, which starts NextZXOS from a copy of an SD card image in MAME. Python needs Pillow, and `work.py` numpy.

| Test | Needs | What it compares |
|---|---|---|
| `test/rules/run.py` | a C compiler | `src/rules/`, compiled for this computer, with the original's code in a small Spectrum: the whole state at each pass of the races in `RACES` |
| `test/rules/work.py` | the logs of `run.py` | nothing: it works out the numbers of `pass_time` again |
| `test/next/race.py` | HARNESS, and the logs of `run.py` | the same races on the Next, and the time with the original's. It counts the frames with no new picture |
| `test/next/look.py` | HARNESS, the logs of `run.py`, `art/` | the glass of the large TV, from sprite memory and the tilemap, with the finished pictures, pixel by pixel |
| `test/next/sound.py` | HARNESS, the logs of `run.py` | the notes of a race and the tune of the menu with the original's bytes |
| `test/next/scenes.py` | HARNESS | the loading screen. It also makes pictures of every scene, to look at |
| `test/leaks.py` | a build | the NEX and the files for git have no bytes of the original |

`-r` tests the release build. Without it, the tests take the debug build. `race.py -60` runs with the video at 60 Hz. `race.py -w` keeps everybody near the player, more than a race ever has, and compares nothing.

After a change, run the tests of what changed: the rules need `run.py` and `race.py`, the drawing `look.py` and `race.py -w`, the sound `sound.py`.
