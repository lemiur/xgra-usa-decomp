# Source rules

The rules are those of the [Hard Hitter Tennis project](https://github.com/lemiur/hard-hitter-tennis-decomp/blob/main/AGENTS.md). The most important ones, and what is different here:

- **What counts:** every instruction and every address is the original's (`python tools/compare.py`), and `build/bin/rules` has no [match] finding. A function that differs, or that matches only with a guess, doesn't stand in `src/`:
  its best version goes to `notes/open/NAME.c`, with what differs, why it stays open and what was tried.
- **Start from the [prototype](https://github.com/lemiur/xgra-prototype-decomp):** `python tools/proto.py NAME` prints its version. Over half of the functions have one, and many differ from it in earnest. Keep its comments only where they are true here.
- **Asserts and debug messages:** the prototype's asserts left nothing here, no text and no test. Write nothing in their place. `DebugPrintf` and `printf` are real functions; write the calls that the code has.
- **Names** are the recorded ones, odd spellings included. A local that the compiler did without isn't recorded: take the prototype's name (`config/prototype_locals.csv`), else a plain name in the same style. An inlined function has no
  name in the debug info: it is the prototype's, or ours and says so (`// our name`).
- **Constants:** `include/names.h` has two parts, the original's names, from the prototype's asserts, and names of ours. A name of ours needs proof of its meaning (the function that takes the number, a table, a text of the game) and
  several places that use it. A number without proof stays a number. Values of Sony's libraries have Sony's names and stand in `include/library.h`. A replacement can change the code where the type changes
  (`& 0xFFFFFFFD` is unsigned, `& ~2` is not).
- **Generated files:** `include/types.h`, `functions.h`, `globals.h` and most lists in `config/`. Change `tools/extract.py`, not the files. `config/inlines.csv` comes from `tools/inlines.py`.
- **Nothing from the executable** stands in the project. What the original's source had as a dump of a resource (XG4FONTS.c) is written out by `extract.py` (`CONTENTS`) into `include/*_data.h`, which git ignores.
- **Inline functions:** one that several files use stands once, in its header under `src/`. A change in a header can break functions in up to 40 files: run `compare.py` afterwards, not only `match NAME`.
- **Globals in several files:** some come from headers without `extern`; `include/globals.h` lists them. With -fcommon that is one variable. `rules` allows it where the records show it.
- **The compiler** needs no workarounds and has the same flags for every file. Compile only through `tools/build.py`, `tools/compare.py` or `match`. NOTES.md has the evidence.
- **Macros of our own** are in `include/library.h`, marked as ours, and used only where compiling confirms them. NOTES.md, "The source", lists those that don't come from the prototype.
- **Dead code (R17):** at `-O2` the comparison doesn't prove a local that is never read, an empty `if`, or a statement without effect. They are left out, even where the prototype has them.
- **Odd forms (R17, R4)** stand only where the original's code shows them, and a comment never excuses one. `config/accepted.csv` lists each single place with its evidence: a local that is set and never read, an empty macro, an empty `if`,
  code behind a `return`, the byte macros on a u32. `rules` compiles each without the form, and the entry counts only while the function matches with it and has other instructions without it. The two `if`s in CycleRenderBikeWithSusp that set
  speedScale are the only such place that `rules` doesn't notice. NOTES.md, "Odd forms", has the evidence for all.
- **`volatile` (R17):** a global or a member needs a `// volatile: <evidence>` note, which says what the code does. The tables are VOLATILE and VOLATILE_GLOBALS in `tools/extract.py`. A `volatile` local is never allowed.
- **Inline assembly (R18):** only where the original has instructions that C can't give, and only for the stretch that has them, through a macro of `include/library.h` or in an inline function of a header. Five functions of DaveWeather.c are
  (nearly) nothing else. In an inline function of a `.c` file it needs `// our name` and lines in `config/inlines.csv` that prove it (BikeShieldMorphRow of cycle.c). A function that was assembly as a whole is listed in
  `config/original_asm.csv` and doesn't count as matched.
- **Bytes of a colour (R4):** a macro may index them, `((u8 *) &(colour))[1]`, when the value is a sFeckColour. Outside a macro, or for another type, it stays a finding.
- **Lost texts:** `config/lost_texts.csv` has eighteen of game.c and one of XG4Camera.c, each with its address. Their code is lost, so don't make it up.
- **Layout:** four spaces, the function's brace on its own line, other braces on the same line, always braced, at most 150 columns. Functions stand in the order of the original's lines, not of their addresses. The original's layout is
  unknown.
- **C dialect:** gnu89, declarations at the top of a block. `long` is 64 bits, pointers and `int` are 32.
- **Tools:** new ones in C. `tools/` comes from the Hard Hitter and Go Go Golf projects, so parts of it speak of those games, or of `HH_GAME`, which isn't needed here.
