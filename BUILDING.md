# Building drumchop

drumchop is built the way any pack by anyone is built: with open-field's own tools, linker scripts, the base's card header and open-field's profile of OS 1.7.3, and nothing else of open-field. `open-field.json` names the commit of open-field they are taken from. drumchop changes no place of the firmware, so it has no table of places. The build needs no firmware file and reads none.

## What you need

- A checkout of [open-field](https://github.com/LaP0573/open-field) that has the commit `open-field.json` names (`0a202aac2d72c55020e55896beda54d669dd63bd`, on open-field's `main`). It does not have to stand at that commit: the build takes the files out of the checkout's history with `git archive`.
- The toolchain in that checkout's folder `open-xy/`. open-field's [docs/build.md](https://github.com/LaP0573/open-field/blob/main/docs/build.md) says how to get it. Or name another folder with `--open-xy`.
- Python 3.10 or later. The build uses the standard library only.

## Build

From this repository's folder, with open-field cloned beside it:

```bash
python -I build.py --open-field ../open-field
```

It builds into `out/` (the folder must be new or empty; name another with `--out`), and prints:

```
the same  drumchop.pack    42526 bytes  93082c9a2cbf1f4d389beba9173d7e8e577c20397ab42ecaa20f9adcb1799073
room: 39428 bytes of pack room (body 27856 + lists 11572)
```

`the same` means the file came out byte for byte as `built.json` keeps it, and as `drumchop.pack` at the top of this repository is. It answers 0 then, 1 when the file differs, and 2 when it could not build. The full log of each step is `out/build.log`. After a change to the sources, `--update` writes `built.json` and `drumchop.pack` anew.

The build makes the directory of pictures (`drumchop/drumchop_pictures.s`) and the card (`drumchop/drumchop_card.s`) again from `drumchop/recipe.json` and stops when either differs from the file kept here.

## The page's picture

`drumchop/drumchop.svg.make` holds picture instructions: the unit puts the page together from its own `drum2.svg` and `op_font_34.svg` each time the page is made. The file carries numbers (which stretches of the unit's pictures to take) and a few shapes of drumchop's own, never a byte of TE's pictures. `drumchop/dc_face.h` holds the places of drumchop's texts on that page. Both are made by `tools/drumchop_face.py` from a copy of your own unit's `content/display`, kept outside this repository:

```bash
OPEN_FIELD=../open-field python3 -I tools/drumchop_face.py make <your copy of content/display>
```

It checks the stock pictures by size and CRC-32 first (OS 1.7.3's), checks that every text of drumchop's fits on the screen, and writes the two files. `made OUT.svg <display>` writes the picture the unit makes, for a look: never put it into a repository.

## Checks on a computer

```bash
OPEN_FIELD=../open-field sh tests/run_tests.sh
```

Under the address and undefined-behaviour sanitizers: `host_test` runs the plain code (`drumchop/dc_core.h`: the key records' fractions for every frame both ways, TRANSIENT on synthetic loops with known hits, EVEN, BEAT, the tempo's float, the maps, the peaks, and the analysis step held bit for bit to version 8's); `page_test` runs `drumchop/drumchop.cpp` itself with the base's helpers and the unit's words stood in for (both views, every gesture, the drop, the keep, undo, LAZY, copy and paste, snap, mono, a sample too short, the painting, the order of every write, seeded fuzz of every input). Both need a C++17 compiler and nothing else.
