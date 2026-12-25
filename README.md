# XGRA: Extreme G Racing Association decompilation (USA)

A byte-matching decompilation of **XGRA: Extreme G Racing Association (USA)**, PlayStation 2, SLUS-20632. Its executable has the debug info, so types, names, source files and lines are the originals. It is optimised.
A prototype of September 2002, built without optimisation, has a decompilation of its own (https://github.com/lemiur/xgra-prototype-decomp), and this one started from that source.

**Progress: 2,540 of 2,547 functions** of the game's own code compile to the original's bytes, 98.78% of 1,050,044 bytes, and 117 of the 124 files are complete, constants included.
Seven functions are missing, one in each of the other files: `notes/open/` has the best version of each, with what differs.

NOTES.md says what differs from the prototype, how the compiler was found, which odd forms the source has and why, and what is still open.

No executable, picture, sound or other file of the game is in this repository, and neither is a compiler. You need your own copy of the game. One source file, XG4FONTS.c, was nothing but the game's fonts as numbers (90,760 bytes):
they aren't here either, and step 3 of the setup takes them from your executable. The texts that stand in the code are here, because the source doesn't match without them. They belong to their owners.
This is an unofficial project, not connected with the game's developer or publishers.

## Setup

1. Put the release's executable in `orig/` as `SLUS_206.32.elf` (12,104,796 bytes). SHA-1: `e442b3063ad9dd5515d1071204e0ba4ff14ab7d4`
2. Get `ee-gcc2.95.3-114` and `ee-gcc2.9-991111` from [decompme/compilers](https://github.com/decompme/compilers), each in a folder of its name under `~/ps2-compilers`. For another place, change "compilers" in
   `config/toolchain.json`, or set `HH_COMPILERS` in both Windows and WSL. The scripts are written for Windows and run everything in WSL: SN's compiler and assembler are Windows programs, which WSL starts by itself, and Sony's
   preprocessor is a Linux one. Plain Linux isn't tested.
3. `python tools/extract.py` has to come first: it writes `include/xg4fonts_data.h`, without which XG4FONTS.c doesn't compile. Then `python tools/build.py --types`: all 7,213 layout checks must pass.
4. Build the C tools with the host `gcc` in WSL: `wsl.exe -e make -C tools`. They go to `build/bin/`.
5. `python tools/compare.py` (about a minute) must say `2540 of 2547 functions match` and end with exit code 0, and `wsl.exe -e build/bin/rules` must report 0 [match] findings.

You need Python 3.9 or later. `pip install capstone` adds instruction text to the listings.

Two tools use the prototype as well, if you have it. `tools/proto.py` reads its source: set `HH_PROTOTYPE` to the folder of a clone of its repository. `near` reads its executable, `orig/SLES_000.00`
(SHA-1 `d3f700c5545f447dacd966306c179b3d34e660fc`); with that file in place, `extract.py` also writes `config/prototype_locals.csv` anew. Nothing else needs them.

## Working on a function

```
python tools/show.py CycleUpdatePosMat                  # instructions with source lines, inlined functions, variables with registers
python tools/show.py XG4/CODE/main/src/cycle.c          # a file's functions, in order
python tools/proto.py CycleUpdatePosMat                 # the prototype's version, without its asserts (-a: with them)
python tools/compare.py --todo 20                       # the smallest functions still to do
python tools/compare.py                                 # the gate: build what changed and compare everything
```

The C tools run in WSL. From PowerShell, put `wsl.exe -e` in front:

```
build/bin/match CycleUpdatePosMat                       # compile, compare, and show what differs by statement (-a: every instruction)
build/bin/match XG4/CODE/main/src/cycle.c               # one line for each function in the file
build/bin/near CycleUpdatePosMat                        # near-twins in this game and in the prototype
build/bin/rules                                         # check src/ against the source rules (exit code 1: a [match] rule is broken)
```

- Below a MATCH, `structure:` means that the bytes are right but the records suggest another form. In optimised code many of these lines come from inlined functions and mean nothing.
- `CONSTANTS`, `ORDER` and `DECLARE` lines are about the constants and variables of a file as a whole. `ABSENT` is a static function that nothing calls yet, so that the compiler drops it.
- "2 files count without their lost texts": game.c and XG4Camera.c have texts that no code reads. NOTES.md, "Lost texts".
- The machine drafts of `build/bin/draft` are made for unoptimised code. Here 21 of the 2,547 functions match untouched (`bash tools/draft_measure.sh`), so they are no help.
- To use another source folder: `match -s DIR`; `HH_SRC` for `near` and `rules`; `HH_SRC` and `HH_BUILD` for `compare.py`. `HH_JOBS` limits the parallel jobs.

A function counts as matched when its length and every instruction are identical, every address points at the same function, variable or constant as in the original, and it declares
the same static variables. It must also pass the [match] rules (`rules`); until then it stands in `notes/open/`, not in `src/`.

## Which files

`src/` is the original's `X:/Dev/`: `XG4/CODE/main/src/cycle.c`, `Libraries/MATHS/inc/vecmat.h`. The files keep the spelling of the debug info. An inline function of a header stands once, in its header; the debug info tells which
instructions came from which of its lines, and `config/inlines.csv` has the result.

**Left out:** zlib, which is public source, and the two C++ files of MATHS (`Spline.cpp`, `Bezier.cpp`). Sony's, Logitech's and the C library have no debug info. `tools/game.h` and the top of `tools/stabs.py` decide this.

## Compiler

| | |
|---|---|
| Compiler | SN Systems ProDG for PS2, `ee-gcc2.95.3-114` (`cc1.exe`), C |
| Assembler | SN's own, `ps2eeas.exe` of the same release |
| Preprocessor | Sony's `2.9-ee-991111` |
| Flags | `-O2 -g -G8 -ffast-math`, for all files; assembler `-g -G8`. Not `-fno-common` |

NOTES.md has the test of the combinations. There are no workarounds in the compiler.

## Layout

| Path | |
|---|---|
| `src/` | the decompiled C and the headers with inline functions, in the original's folders |
| `include/types.h`, `functions.h`, `globals.h` | generated from the debug info; don't edit |
| `include/xg4fonts_data.h` | not in the repository: the game's fonts, which `extract.py` writes from your executable. git ignores the file |
| `include/library.h` | our macros, and what the game uses of other people's libraries: functions, registers and values. Written by hand |
| `include/names.h` | constants that no debug record has: first the original's names, which the prototype's asserts give, then names of ours, each group with its proof. Written by hand |
| `config/functions.csv`, `headers.csv`, `header_lines.csv`, `variables.csv`, `symbols.csv`, `prototype_locals.csv` | generated by `extract.py`: functions, lines of headers, variables and symbols, and the prototype's locals |
| `config/inlines.csv` | generated by `tools/inlines.py` from the functions that match: which inline function stands on which lines of a header or a .c file |
| `config/original_asm.csv`, `accepted.csv`, `lost_texts.csv` | functions that were assembly in the original; single places with a form that a rule forbids, each with its evidence; texts that no code reads. `rules` and `compare.py` check them. AGENTS.md says when |
| `config/toolchain.json` | compiler, flags, and the include folders of each project |
| `docs/idioms.md` | which C gives which instructions. The first section is about this release |
| `notes/open/` | the best version of each function that doesn't match, or matches only with guessed statements, `NAME.c` |
| `NOTES.md` | what is known about the game's source and the compiler, and what is open |
| `AGENTS.md` | the source rules |

## Is the comparison to be trusted?

`build/bin/mutate` plants a mistake in every matching function and compares again. A round on the finished source (2026-12-25, `mutate -s src -n 1 -r 20261225`) planted 1,761 mistakes. 1,635 of them compiled, and 6 of these still
matched. All were read, and none is a hole: they compile to the same code (an index inside `sizeof`, the size in a pointer cast twice, two `case`s with equal arms), stand behind a `return`, or change the size of a local array within its
padding. In another test each of the 23,841 addresses in the matching functions was changed in the original, one at a time. All but 14 were noticed, and in those the other address holds the same value. NOTES.md, "How far the checks can be
trusted", has the details.

The self-tests of the tools are in [Hard Hitter Tennis](https://github.com/lemiur/hard-hitter-tennis-decomp), where the tools come from.

## Not done yet

- Seven functions are open.
- The game was never run for this project. What the comments say about it comes from reading the code.
- There is no link step: functions are compared one by one, and no complete executable is built.
- The names of about 300 locals, of many constants and of about 30 inline functions are ours or the prototype's, because this release's debug info doesn't have them.
- Several forms of source can give the same optimised code. Where the records suggest another form than ours, `match -l` says so; these notes were not settled one by one.
