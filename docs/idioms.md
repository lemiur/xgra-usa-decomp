# What GCC makes of C, and how to read it back

This project's compiler is SN's GCC 2.95.3 (build 114) at `-O2 -ffast-math`. **The first section is about it and was found in this release. The rest is carried over** from other games, with their function names, counts
and documents (`docs/older-releases.md` and `games/` are those of [Hard Hitter Tennis](https://github.com/lemiur/hard-hitter-tennis-decomp) and [Go Go Golf](https://github.com/lemiur/go-go-golf-japan-decomp)): the sections on optimised files are the closest relatives; those about `-O0` hold for the prototype.

## Found in this release (SN's 2.95.3-114, -O2 -ffast-math)

A function of this game that shows the point is named in brackets.

### What the records tell

- **The line numbers are nearly a transcript.** `show.py` prints them for each instruction, also in headers. A line without code only stays in the records if a block starts or ends behind it, or if a line between it and the next
  one had a record as well; so `[4219]` in front of 4223 can mean that a statement stood there whose code went elsewhere (`bStarting = 1;` in a delay slot, SoundProcessTrigger).
- **An inlined function is a block with its parameters.** The records list the locals of an inlined function in reverse at depth 1 and as declared at depth 2; its parameters the other way round. Without such a block the
  original wrote the member directly: `&gXG4CameraVar.XG4Camera[ct].pos`, not XG4CameraGetPos(ct), and the loop's registers differ (WeaponControlNuke).
- **A block without variables** is a local that the compiler removed, not a call without a prototype: `s32 pad = pParams->uParameters.scInt[0]; F(pad);` (ScriptFnFeckSetActivePad).
- **Locals that leave no record at all:** one that only holds a constant, a pointer that the loop optimiser replaces, a copy of a global's address, a register local whose address is taken. They still count: see "Locals without a record".
- A function's own block ends before the epilogue when it has a `return;` in the middle, and at its end when it hasn't (AnimObjRenderXG).
- A `static` that the code no longer uses has a record. `match` says `static X: missing`; it belongs into the function.
- The place of a global's record among the functions is its place in the file when it has a value. One without a value comes at the end.

### Declarations that change the code

- **A small array of another file that is reached with `lui`/`addiu`** was declared without a size in the original's header: `UNSIZED` in `tools/extract.py` (gInputPadMapping). A small scalar of the same file reached through `$gp` has a
  value, `int x = 0;`; without one it is common and takes `lui`.
- **`extern const` outside the file that sets it:** the bound of `for (i = 0; i < gPlayerVar.numPlayers; i++)` is read once although the loop calls functions (PickupProcessAll). `CONST_ELSEWHERE` in `tools/extract.py`.
- **The return type of a library function:** `$v0` is free behind the call only when it is `void` (sceGsSetDefDBuff, mpegStrPlay). SplineGetPosVel returns a `bool`; with `void` the next register is another one (CountDownRender).
- FLT_MAX is a constant of the compiler's own in `.sdata`, loaded with `lui; lwc1` (XAI_ModifyILTs). `ffff7f7f` in a listing is that, not a global without a name.

### Floating point under -ffast-math

- `sqrtf` and `fabsf` are single instructions; `sinf`, `cosf`, `atanf` are calls. MIN and MAX of floats become `min.s` and `max.s` by themselves (XG4ColSphereCast). MINF and MAXF, which are assembly, stood only where the records
  have `__result`, `__a` and `__b` (ControlsDampedInput).
- **Products with a constant are regrouped:** `x * 0.05f * (20.0f - y)` becomes `x * (0.05f * (20.0f - y))`, `a * (b * 15000.0f)` becomes `a * 15000 * b`. Where the original multiplies as written, the first product or the constant was in a
  local of its own: `speed = a * 225.0f; x = speed * b;` (Criteria_Update), `f32 camScale = 15000.0f;` (WeatherRainBlobControl). `a / 5.0f * c` keeps its order, `a * (c * 0.2f)` doesn't.
- `x / const` is `x * (1 / const)`. Odd factors read back: 58.823524 is `/ 0.017f`, 0.00392157 `/ 255.0f`, 0.0009765625 `/ 1024.0f`. 0x3c8efa35 is the literal 0.017453292f; `DEG2RAD(1.0f)` is one bit more (XRotate). A literal such as
  0.008333333f is the original's own when `1.0f / 120.0f` comes out one bit higher (XG4CameraParticleClip).
- **Sums and products keep the order they are written in**: the left operand is the left register of the original's `add.s` or `mul.s`. When only registers differ in vector code, exchange the operands first: `Vec3_Add(&a, &a, &b)` against
  `Vec3_Add(&a, &b, &a)` (XG4CameraFollowBikePredict), `a + b * i` against `b * i + a` (XEffectsDepthOfField). `-5.0f + x` is an `add.s`, `x - 5.0f` a `sub.s` (ObjectBikeSmallSetup).
- **Comparisons:** `if (d > max) { continue; }` is `c.olt max,d`, a nested `if` `c.ole`. `if (!(a < b))` becomes `b <= a`: when the original has `c.olt.s` and jumps over an assignment, the source had an empty branch for `a < b` and the
  assignment in its `else` (ParticleSystemUpdateGeneric). `a >= b` and `b <= a` load in another order (CardSlotCheckFreeSpace).
- `-(f32) F() * 0.001f` is `cvt, neg.s, mul.s`; `-F() * 0.001f` a `negu` in front of the `cvt` (WeatherRainCloudControl). `f = (f32) i + (f32) F();` adds floats where `i + F()` adds integers (WeaponControlLev_Gunturret).

### Integers

- `addu v0,v0,s1; andi v0,v0,0xffff` in front of a `return` of a u16: the sum went into a u32 local first (RandomGetRange2).
- A division by a constant with the check `beql c,zero; break 7` needs no local for the divisor: the plain literal gives it too (WeatherWhiteoutFade).
- `time = n + time % n;` is `addu time,n,rest`; in two statements it is `addu time,rest,n` (AnimOutputFrame). `t - (x - 400)` becomes `t + 400 - x`; written like that it becomes `(t - x) + 400` (WeatherRainCloudControl).
- `slt` between a u32 count and a s32 counter: the count is cast, `ct < (s32) gCycleVar.numCycles` (WeaponControlCannon).
- A chain of ORs takes its constant where the source has it: `t1 | t2 | t3 | 0x10001 | (x << 4)` (XRenderObject). `(u64) (u32) (a | b) << 32` for a packet word; without the `(u32)` two registers change places.
- `(x & 2) == 0` as a value is `sra; xori; andi 1`.

### Conditions, jumps and equal ends

- **Equal ends of two arms are merged, but only after scheduling.** Signs that a statement stood in both arms: code behind the `if` doesn't mix with it (WeaponControlHeatseeker); a member is stored and loaded again in the very next
  instruction (XAIGetStartGrid_t_Pos); a constant sits in a saved register outside a loop although it is used once (XReportTimeBars). `if (a) { p->h = h = 512.0f; } else { p->h = h = 480.0f; }` (DaveWeatherSetupCameraMatrix).
- `bnez x,L; b end; L:` for an early return: it had a statement that was deleted late, a store of a value the member already has: `if (!p) { v->num = 0; return; }` (PickupInit).
- **Inline functions with a condition:** `return p ? a : b;` and `if (!p) { return b; } return a;` both end as one `movn`, but only the second hides the values from the statements before it (CycleGetInput, XG4CameraGameloopUpdate).
  `if (x >= 10 && x <= 25) { return true; } return false;` is `li 1; sltu; movn`, `return x >= 10 && x <= 25;` a `sltiu` (PhysicsApplyModifiers).
- `beq 1; bnez end` in place of `beqz; beq 1`: a third `case` with only `break` (XG4CameraRaceover). A `beq` for each of several cases in place of `sltiu`: each case had its own copy of the statements (WeatherRainSetup).
- A `switch` loads its constant first, an `if` doesn't (SoundWeaponSubSetupRocket).
- A dead `li v0,1`, or a load without a branch, is an `if`/`else` with two equal arms (FogControlUpdate).
- Three compares without a branch are an inline check whose result nothing uses (Mat33_IsUnit, PhysicsInitCycle).

### Loops

- Moved out of a loop, or not: the loop optimiser counts instructions, before equal ends are merged and dead code is gone. A constant that is hoisted only on your side means that the original's loop was larger: the same statement in both arms
  (XAIWeaponBikeTargets), or locals that are set to 0 and never read (SoundProcessTrigger).
- A pointer to the element: `p = &table[n]; p->a = ...` against `table[n].a = ...` differ in the base that the loop pointer gets (TriggersFogDefault). Constants in registers in front of the loop, one address register with `+0` offsets, or a loop
  that ends in `slt` on the address, all point to a pointer local (MpegPlayAllTextures).
- `return;` in place of `break;` at the end of a `for` body leaves the test at the end; with `break` the loop is turned (Col_TriArrayOBBHierIntersect). An endless loop that is entered in its middle is `for (;;)`, not `while (1)` (XAISplineAdjustT).
- A counter over two arrays with different first index: `for (n = 255; n < 319; n++) { a[n]; b[n - 255]; }` counts down over two pointers; `a[255 + n]; b[n]` doesn't (SndKickTheIOP).
- Moving an array by one element: `memcpy(&a[i], &a[i + 1], sizeof(...))` and `a[i] = a[i + 1];` give different loops (WeaponElectricalUpdateBike). For single structures, too, `memcpy` gives other registers than `=` (ControlsGetControls).
- Two loads in a loop that ends in `while (*p != -1)`: a do-while with `x = *p++;` (XG4ColFindPolysApproxInBoxEx).
- Empty loops of five `nop`: the loop is there, what it did in a debug build isn't.

### Locals without a record

- **A class pointer** (`sWorldRenderClass *pWorldRender = &gWorldRender;`): a `lui` on a line among the declarations, and an address register that only some of the accesses share (WorldRenderProcess). Whether `gPSysClass.x` or `pPSysClass->x`
  stood in the source shows in the address: `addiu v1,a1,%lo; lw N(v1)` against `addiu a1,a1,%lo; lw N(a1)` (ParticleSystemRenderGeneric).
- **A pointer set in front of a call** decides which address the loop optimiser hoists as `lui gX+OFFSET` (ShadowDoShadows). A copy of a node pointer keeps the register of an inline function's parameter alive over a call (XAIGetLookAhead_t_Pos).
- **A local that only holds a constant** can decide which values leave a loop first, and so exchange two saved registers (setImageTag). `i = 0;` at the top *and* in the `for` gives `move i,other_zero` (FeckLibInput).
- **A recorded local in another register** than yours is often assigned once more in code that is gone (ControlsDebugInfo), or holds the argument of an inline function: `tempval = x * x + z * z; dist = Math_Sqrt(tempval);` (WeaponLev_GunturretAim).
- **An expression in two calls** lands in one register with its own temporaries; a local for it takes others when it is set elsewhere too (GameRaceUpdate).
- **Stack slots** of a block's locals are free again at the end of the *enclosing* braces: `else { if (b) { sVec3 v; } }` frees v for later blocks, `} else if (b) { sVec3 v; }` doesn't. A frame that is 16 bytes too large or too small can
  be just that (ParticleSystemUpdateGeneric).

### Where functions stand

- Inline helpers of a library's `.c` file stand at the top of the file; `show.py` gives them low line numbers. With that alone six functions of the prototype matched untouched (Collision.c).
- An inline function must be defined in front of the function that inlines it: Mat33_Det stands in front of Mat33_CopyInverse.
- Where a call of an inline function stands, in front of or behind a calculation, can change the registers of the whole function: XDMAAddFlush took XRenderObject from 344 different instructions to 32.

### When only registers differ

- Move an initialisation from the declaration to where the value is first needed, even when it leaves no code: `damageDone = damage;` inside the `if` (DestructDamageReceive).
- Exchange operands, turn comparisons round, look for a local without a record, then for an assignment that is gone. The compiler's own dumps say which variable was served first: the priority is `floor(log2(uses)) * uses / length`. In two functions
  that showed which variable had one use too few.

## Found in [Funkmaster Flex](https://github.com/lemiur/funkmaster-flex-usa-decomp) (SN's GCC 2.95.3-136, 2026-12-25)

- **`const` on a local at `-O0`.** A `?:` that is stored works out the address once, and then either stores behind both arms (`b`, one `sh`) or in each arm (two `sh`). It does the second when the tested variable is `const`: SE_delay,
  `const int t = ...; buf[pos] = t >= -32768 ? MIN(32767, t) : -32768;`.
- **Sizes in locals at `-O2`.** Loops up to a number and loops up to a local that holds the same number give other code: the compiler learns the value too late for some of its steps. A register that holds `j + 1` through an inner loop, and a
  constant that is moved out of only one of two loops, point to this (setLoadImageTagsGeneral: `int mbx = 20; int mby = 15;`).
- **A value set twice at `-O2`.** `x = 0;` at the top and again in front of the loop leaves a `move` from one register that is 0 to another (snap_grid_to_cell).
- **A member read again and again, or kept in a local.** Other registers at `-O2` with the same instructions often mean a local without a record: grid->x in process_grid_selection, `valueL` and `lowval` in envelope_process_track. The order of
  the loads shows which is read first.
- **A constant that is divided by** and stays in a register was set just before the statement, not at the top (draw_spectrum).
- **`volatile` at the definition only** is accepted by the compiler next to a plain `extern` in the header. Compare the uses in the defining file with those in others: a load or store that stays out of a delay slot, against one inside.
- **A statement without code** (`__asm__("")`) stops the compiler from moving and joining instructions. That release had one in place of some messages, `MESSAGE_GONE()`; that project's NOTES.md has the evidence.
- **Inline functions** come out at the end of the file, but the recorded lines say where they stood in the source. The function in front of which they stand must see them there, or it calls them.
- **A member assigned to itself** in one release can be a macro that does something in another (the squeezed picture of the NTSC release).

## Optimised files, found in [Music 3000](https://github.com/lemiur/music-3000-europe-decomp) (2026-12-24)

Ten files have `-O2`, dj_supermixer.c has `-O1`. The debug info lists most locals, but not one that was merged with another, that only holds a constant, or that comes from a division (`mflo`).

### -O2: values and registers

| code | source |
|---|---|
| a constant stays in a register for `mult`, `div` or `div.s` | a local with that value: `float nr_lines = 256.0f;`. `x / 256.0f` turns into a multiplication |
| `li v1,-1; slt t,v1,x; addiu y,x,15; movn y,x,t; sra 4` | plain `x / 16`, signed |
| `slt; movz` or `movn` | `a < b ? a : b`. `<=` and `>=` come from library.h's MIN and MAX |
| `move v1,T; movz v1,n` | `cond ? T : n`, with n read into a local before. Read in place it gives `movn` |
| `li a,1; slt c,i,n; movn a,zero,c` | `if (i >= n) { a = 1; } else { a = 0; }`. The other order, or `?:`, gives `slt; xori` |
| two of three locals change registers | the two may be initialised in a statement of their own: `maxr = maxi = 0.0f;` |
| the only difference is that two locals have each other's register | their scope: put one into the block where it is used (hum_spawn_finished), or the names are the wrong way round (findNote: the debug info gives the register) |
| `(y + r * t + 2) + t` in this order | `y + r * t + (t - 2) + 4`: write what the numbers mean (offset 4, height t - 2). Every form with a plain `+ 2 + t` failed |
| `a = 0.0f; b = 0.0f;` / `a = b = 0.0f;` | `sw zero` / `mtc1` |
| a chain of constants, or-ed in several steps | some came from locals: literals alone are folded into one |
| `lb` for a parameter on the stack that the debug info calls int | it is a `char` (NARROW in `tools/extract.py`) |
| `memcpy` that begins with `or; andi 7` and has two loops | a structure of more than 64 bytes. An assignment gives one loop |

### -O2: jumps and loops

| code | source |
|---|---|
| an early exit goes to the function's last `return`, and the variable is used once less than in your version | `break` in place of `return x`. `if (c != 0) { continue; } break;` and `if (c == 0) { break; }` differ in the jump |
| `return x; ... return y;` with the jump the other way round | `if (!(a < b)) { return y; } return x;`. For floats `a >= b` is another instruction |
| `slt; beqz; slt; xori` / two jumps to `li v0,1` | `return a && b;` / `if (a && b) { return 1; } return 0;` |
| the loop counts down | without calls in it the compiler turns `for (i = 0; i < n; i++)` round itself; with calls the source does it |
| a store never stands in the delay slot of the jump behind it, or a global is loaded twice without a store in between | the global is `volatile` |
| no tail call at the end / tail calls | `if (n <= 0) { return; }` at the top / `if (n > 0) { ... }` around everything |
| `*to++` in all arms, one `addiu` behind them | the same: the compiler joins them |
| `$v0` is free right behind a call | the function returns nothing |
| functions in another order | `inline` functions come out at the end of the file |
| 4 `nop` more before a jump back, in a loop that isn't short | the assembler, not the source (Load_Video_Library_Riff) |

### -O1

| code | source |
|---|---|
| `move v1,zero; sll v1,v1,2`; addresses worked out again in each block; lines in order | how to tell `-O1` |
| (x_offset + 75) worked out in front of the loop | `x + 75 + x_offset`; `(n - 2) + track` is `n + (track - 2)` |
| `li 2; slt; movz` / `slti; movn` | `x < 3 ? 1 : 2` / `x > 2 ? 2 : 1` |
| which of two loads leaves the loop first | the order of the operands: `info.y + xyz.y` |
| the shift stands in front of the multiplication | `(n - 1) << 1`. `* 2` lets it move |
| the compiler stops with "Internal compiler error in function const_hash" | a structure copied from a constant element of an initialised const table. The original had a local with initial values |

## Optimised files (-O2), from [MTV Music Generator 2](https://github.com/lemiur/mtv-music-generator-2-decomp): render.c, rendfunc.c, file.c

There are no drafts and no recorded places of locals, but the debug info has the register of each local that has one.

| code | source |
|---|---|
| `sltiu` or `sltu` at the end of a loop over a table | the bound is unsigned: `i < sizeof(t) / sizeof(t[0])` |
| `(x + 4) + pos` against `x + (pos + 4)` | the grouping is kept: `(x + 4 + pos)` and `(x + pos + 4)` are different code |
| `c.lt.s` in a minimum or maximum | `a < b ? a : b`, `a > b ? a : b`; the MIN and MAX of library.h give `c.le.s` |
| `mov.s` in the slot of `bc1f`, one result | `if (r < 0.0f) { r = 0.0f; } return r;` |
| two loads of the result | `if (r < 0.0f) { return 0.0f; } return r;` |
| `slt; movz` or `movn` | `MIN(len, x)` of ints; `if (x == n) { w = ...; }` on a local |
| no `j` to the last function called, where another function has it | something stands behind the call, or the function begins with `if (!p) { return; }` |
| `lbu` from the caller's stack when the function starts | the parameter is `unsigned char`, though the debug info says `int` |
| `move` of the first register behind `sra; sll; subu` | `a / 2048` followed by `a % 2048` |
| the body of another function inside, and that function as well | it is `inline`, not `static` |
| a constant that isn't folded, `li v1,128; dsll v0,v1,8` | a variable; it leaves no record |
| two line numbers for one call | the last argument had a statement of its own: `frame = a - o * b; f(x, frame);` |
| an address that starts at `t + 16` and has a line of its own for its step | a second counter, `t[nr]` with `nr++` in the body |
| many lines between a `switch` and its first statement | each case has its own body; the compiler merged the equal ones |
| `mult a,s0,a` against `mult a,a,s0` | the order of the factors: `o * lag` against `lag * o` |
| `if` against `?:` for a limit | `if (x < a) { x = b; }` leaves constants alone that `x = x < a ? b : x` folds |
| `x + 16 > 640` in one branch and `x + 160 > 640` in the other | each branch has its own test; only the end is shared |
| `move s3,a2; move s5,s3` at the start | `local = param`: the compiler turns the two around, so s3 is the local and s5 the parameter |

The register of a recorded local says who is who: in render_save_to_mem the second loop counts in s3, and s3 is `offset`, not `i`.

## SN's GCC 2.95.3 at -O0

Each row was compiled, or found by drafts that match with it.

| code | source |
|---|---|
| `lui; ori; mtc1` | any float constant. There is no .lit4 |
| `break 1` behind a call of UAssert or UAssertText | `UASSERT`, `UASSERTTEXT` |
| `b +2; nop; break 1` without a call | an assert whose test the compiler worked out. The text isn't in the executable |
| `lui` and a full address for a small variable of the same file | it has no value where it is defined. With one it is reached through `$gp` |
| `y + z` is worked out in a register other than the product's | `x * (y + z)`. With `(y + z) * x` it is the same register. Only the first product of a sum shows it |
| `lui 0xffff; ori 0xfff0` | `& 0xFFFFFFF0`; `& ~0xF` and `& -16` give one `li` |
| `lui 0xffff; ori; addu` for a small distance back | an index: `p[-2]`. `p - 48` on a byte pointer gives one `addiu` |
| a value of 1 or 0 made by a jump, right before the end | `return a <= b;` |
| a float loaded into `v0` at a `return` of an integer function | `return *(u32 *) &x;`: the scripts take the bits of a float |
| a lone nop where an `if` ends | a label of the source stands right behind the `if`: the compiler puts a nop between its own label and that one |
| two jumps before a block, one to it and one past it, and no condition | `if (0) { } else { ... }`: the first half had only code that the release leaves out |
| two jumps at the end of a loop's body, one back and one out | `do { ... } while (1);`. `for (;;)` has only the jump back |
| `mfc1; move` before a small integer | a cast to that type, `(u8) f`. `(int) f` leaves out the move |
| `andi` of a test for odd numbers uses the other register | `n % 2`, not `n & 1` |
| `jal memset` and single stores for a local array | an initialiser in which most of the listed elements are zero. With `{ 1 }` alone it is copied from .rodata |
| the offset of an array element is added last | the element's type is aligned (`ALIGNED` in tools/extract.py) |
| `cfc1`, `ctc1`, `max.s`, `min.s` | inline assembly |
| two compares for a least or greatest value | `MIN` and `MAX` of library.h compare with <= and >=, `ABS` with >. The other forms match fewer functions |

**The records are better than Sony's.** Every nested block is marked, with its variables, so the scopes of the locals in a draft are the original's. Each address has a second line record with the
number 0xFFFFF: it means nothing, and the tools skip it.

## What the line and scope records give

- **A line per statement.** `.mdebug` has a `$LMn` symbol where each source line starts: its value is the address, its
  index field the line. All 1,897 functions have them. Several can sit at one address: the last is the statement there,
  the others left no code (a brace, a declaration, a statement without effect).
- **A condition has one line however long it is,** so a branch without a line of its own belongs to an expression: `&&`,
  `||`, `?:`.
- **The step of a `for` has the line of its head again.** That is how `for` and `while` are told apart.
- **`} else if (x) {`** is noted at the jump over it, not at the test.
- **Blocks.** N_LBRAC/N_RBRAC mark a nested block only when it has no variables of its own and something was declared in it
  all the same. A call without a prototype does that, because the implicit declaration belongs to the block; so does `extern`.
  The function's own block is marked when no variable is declared at its top. The game called game_SndPlaySystem,
  Magmtx_RotateY and others without a prototype. It matters for floats, which then travel as doubles in integer registers;
  see the table.
- **A nested block with variables isn't marked.** It leaves records without code instead: one for its first line, unless that
  declaration has a value, and one for its closing brace. Which variables are in it isn't recorded.
- **Code moved by the compiler.** Even at -O0 it merges a block into its only predecessor, so a loop's exit code sits at the
  exit test and a lone `return` at the end of the function. The line numbers put it back.
- `show.py NAME` prints lines and blocks now.

## Idioms: what the code shows, what to write

Each row was found by compiling small probes at `-O0 -G8`, and by which form matches real functions.

### Conditions and jumps

"Direct": the last test jumps to the far place itself. "Around": it jumps to what follows, and `b far` comes next.

| code | source |
|---|---|
| last test direct, one test or `a && b` | `if (a && b) { ... }`, also with `else break;` |
| last test around | `if (x) break;` (or continue, return), one test or `a && b` |
| direct, far is a break/continue/return | `if (a \|\| b) break;`: the last test belongs to an `\|\|` |
| around, body follows | `if (a \|\| b) { ... }` |
| `beq far` a few times, then `bnez x, on; b far` | `if (a == 1 \|\| a == 2 \|\| !x) break;`: a last term `!x` turns the last jump round. Not `if (!(... && x))` |
| around in the middle of a condition | two ifs: `if (p \|\| q) { if (r) { ... } }`, not `(p \|\| q) && r` |
| first loop test direct, and not a single test | `while (a && !x)`: the last term is `!x`; or `while (!(a \|\| b))`. Other positive forms are around |
| float tests | always around, so they don't tell |
| single test to the loop's exit, direct | `while (1) { if (x) { ... } else break; }` |
| conditional jump back, then `b` out | `while (f()) { }` |
| conditional jump back at the bottom | `do { } while (x);`, or a `while (a) { ...; if (!x) { break; } }`: same code, and the lines tell. An `if` in front often guards it |
| a draft with gotos: `do { if (!busy) goto on; } while (n++ <= N); error; return -1; on:` | `while (busy) { if (n++ > N) { error; return -1; } }` |
| a lone nop in front of a place that is jumped back to | a label in the source, and a `goto`. No loop has it: `do while`, `while (1)` and `for (;;)` were compiled for opgDataScreen (Go Go Golf) |
| a table entry that leads past the statements behind the switch, to the step of the loop | `case 0: continue;` (PlayerMoneyAdd, Go Go Golf) |
| a step that falls into the place where a goto comes back to, with a nop between | `case 7: skip7:`: the label stands at a case that only the switch's table shows (opgGameMode) |
| the last statement of an `if` is on the line of the next jump, and there is no line for an else-if's braces | the `if` ends in its own `break;` (the menus of opening/) |
| a test for a case that goes to the end | `case 1: break;`: every label has its own `beq` |
| least and greatest entry of a jump table | real case labels, even where they lead to `default` |
| index copied to an unlisted slot, then tests | `switch` |

### Code that is nearly gone

| what is left | source |
|---|---|
| 4 to 28 bytes of stack and nothing else | `if (x) { }`: 4 bytes for `if (a)`, `if (!a)`, `if (a < 0)`, `if (p)`; 8 for `a == 1`, `p->a`, `a & 1`; 12 for `p->a == 3`, `a < b`; 16 to 20 for `c[a]`, `c[a] == 1` |
| 4 bytes of stack more, and nothing else | also an array without its size, `int t[] = { ... };`: 4 bytes more than `int t[3]`. And `p->x++;` as a statement on a member behind a pointer: 4 bytes, where `p->x += 1;` takes none; the same for `--` and for float members. Try both before you think of a vanished test |
| a value loaded and not used | `if (x) { } else { }`, both empty, or `switch (x) { case 0: break; }`: the lines tell |
| the same after `beq a; b end` | `if (a) { } else if (x) { } else { }` |
| `beq a, end` and then an unused load of b | `if (a \|\| b) { }` |
| a test that jumps to the next instruction | `if (a) { } else if (?) { }`: the second test left nothing |
| loads and a float compare without a branch | `if (f > 0) { }` |

**Many of these are debug prints that were compiled out.** docs/older-releases.md shows them with their texts, from releases whose compiler
kept them. 25 calls whose result nobody uses were left behind (`PANM_GetAnimName(index)`, `RwTextureGetName(utl_tex[i])`), often on the line of
the statement before: they are the arguments of a print whose name was defined as nothing. Others were empty in 2001 already. Write the
empty `if` as AGENTS.md says (R17); add no macro and no text.

The kind that leaves only stack can't be seen in the code. After a compile the generator compares stack slots and says between which lines
the missing test was. Then look at docs/older-releases.md.

Before writing an empty branch, try the plain form. `rules` rejects an empty branch that isn't needed:

- `if (x) { } else { A }` is the same code as `if (!(x)) { A }` when x is `a || b`, `!(a || b)`, `a && (b || c)`, or ends in a `<`
  or `>` test of a float. It differs for one test of a number or pointer, for `a && b` and for `f == 1.0f`.
- At the end of a loop, a switch or a void function it is the same code as `if (x) { return; } A` (or `continue;`, `break;`).
  Prefer the jump.
- `if (a && b) { }` leaves only a's load; with an empty `else` it leaves both. `if (a || b) { }` and float tests leave the same with
  and without an `else`, so there the `else` is an invention.
- The last test of an else-if chain keeps its loads only when an `else` follows, or when its body holds something like
  `do { } while (0);` or `if (0) ...`. Plain empty braces lose them.
- The jump over an `else` has the line of the test when the braces were empty, and the line of `} else` when they held a
  statement that gave no code.

### What takes stack at -O0 and leaves no instruction

Measured with the project's compiler, in one frame, to the byte. `p` is a pointer, `a` a local. "Record": whether the line leaves a line record.

| form | bytes |
|---|---|
| `if (a) { }` / `if (p->x) { }` / `if (p->x == 3) { }` / `if (a == b) { }` | 4 / 8 / 12 / 8 |
| the same with a print under it that is gone, with or without braces | the same |
| `if (f(a)) { }`, `if (f(a) < 0) { }` | 4, and the call |
| test of a table entry: `p->arr[a]` / `== 1`; a global one, `ga[a] == 1` | 36 / 40; 28 |
| test of a 64-bit member: `p->l & 0x10`; `IPT_pad[p->n].btn_r & 0x4000` | 28; 60 |
| test of a bit field, `p->bf == 1` | 32 |
| `p->x++;` and `--`, also short, char, float, long and pointer members | 4; `+= 1` takes none |
| `if (++p->x > n)`: the same inside a condition (11 functions of opening/, Go Go Golf) | 4; `(p->x += 1.0f) > n` takes none |
| **`p->arr[a]++;`** | **32**; a global `ga[a]++` 20; `+= 1` none |
| **`p->bf++;`** on a bit field | **28**; `+= 1` none |
| `(*p->ip)++;` | 8 |
| `gi++`, `g.x++` on a global, `a++` on a local, `x = p->x++` | 0: no difference to `+= 1` |
| `int t[] = { ... }` against `int t[3] = { ... }` | 4 more |
| **a nested block of which all code is gone: its locals keep their stack and lose their debug records** | their size and alignment |
| the same in code that can't be reached: behind `return;`, in `if (0) { }` | the same |
| a structure returned in code that can't be reached, `if (0) { f(); }` | the structure (20 for 12 bytes) |
| `({ p->x; })`, a statement expression whose value isn't used | 4; `({ a; })` none |
| `register int q = p->x;`, not used; `register int q = 3;` | 8; 4; no debug record |
| `if (p->x && a) == 1` | 4 |
| an argument of a print that is gone: `f(x) * 2.0f` on a float | 4, and the call |

**No stack:** casts to void, statements without effect, unused results of calls, comma expressions, `?:`, `&&` and `||` as statements, `if (0)`, `while (0)`,
`if (x && 0)`, `if (1)`, `switch (x) { }`, `switch` on a constant, `do { } while (0)`, `sizeof`, labels, prototypes, `extern`, typedefs and
enums in a block, unused arguments of a print. Without locals, code that can't be reached leaves nothing.

**The same code and the same stack:** 119 spellings of tests and loops and 133 of values and assignments, compared in groups (`!= 0`, `!!x`, the constant
on the left, `<= 9` for `< 10`, `x = x + 1`, `a = b = 0`, `(char *) p += 4`, `*(p + i)`, casts and so on). Only `++` and `--` differ.

### Values

| code | source |
|---|---|
| all addresses first, then stores from the innermost | `a = b = 0`; also for structures: `p->v0 = p->pv = p->v` |
| `trunc.w.s; swc1; lw; sw` to one address, `sw` to another | `a = b = (int) f` |
| `add.s x,x` | `x * 2.0f`, not `x + x` |
| `move v0,zero; lw v1; subu` | `x * -1` or `x *= -1`; `-x` is `lw; negu` |
| `(x + (x < 0 ? 2^k - 1 : 0)) >> k` in any form | `x / 2^k`; with `<< k` and a subtraction `x % 2^k` |
| `x >= 2147483648.0f` and two conversions | `(unsigned int) f` |
| the same sum in both arms of a branch | `x += c ? 20 : -20`: the operator was moved into the arms; also for `*`, conversions, compares |
| `!(x >= 0.0) ? 0.0 - x : x` with dpcmp, dpsub | `fabs(x)` |
| two compares and copies for a least or greatest value | `MIN`, `MAX` in library.h, with the limit first: `MIN(1.0f, MAX(0.0f, x))`; see below |
| three stores on one line through `&p->pos` | a vector macro: RwV3dAdd/Sub/Scale, or `SET_VECTOR` (our name) |
| `addiu` or `ori; addu` for a member, then offset 0, 4, 8 | the macro's argument was `&p->member` |
| `li v1,n; move a2,v1; jal memset` | `T x = { 0 };`; a written memset loads the size directly |
| `move a0,rX; move a1,rY; li a2; jal memcpy` | an assignment of a large structure |
| `lui; ld` from .rodata | a double constant; `litodp`, `dpmul` and so on are double arithmetic |
| `slt` on two pointers | `(int) p < (int) q`: pointers compare unsigned |
| `lw` from a 64-bit or 128-bit object | `((int *) p)[i]`; `(int) x` loads all of it |
| `lwu` of a pointer | `(unsigned long) (unsigned int) p`; `(unsigned long) p` gives `lw` |
| `lui 0xFFFF; dsrl32` | the constant 0xFFFFFFFF |
| `li v0,255; and` before `sb` | a written `& 0xFF`; the store alone doesn't mask |
| `negu` in an index | `&p[i * -4]`; `p - i * 4` gives `subu` |
| address with the member offset already in `lui/addiu`: `&spr_info[n].col` | a macro got `&arr[i].member` |
| `(b + a % 16) + (i * 4 + a / 16 * 16)` | `b->table[i]`, with `a` the table's offset. This tells `t1[i + 2]` from `t2[i - 1]` |
| `sll 3; lbu 0x14(fp)` | `(t << 3) & 0xF8`; `t * 8` loads the whole word |
| double in an integer register for a float parameter | the file had no prototype. The draft hides the header's as src/lgt/lgt.c does: `#define F F_with_prototype`, include, `#undef F` |
| address of a member computed first, then its member: `(&game->score)->point[0]` | a macro or a pointer. The plain form gives other code for the 15 matching drafts that keep it (tested one by one). `&(&x)->m` and `(&p[i - 1])->m` give the same code as the plain form, so the draft writes that |
| cross product through such addresses (BALL_Move) | look at RenderWare's `RwV3dCrossProduct`; not tried |
| `sd a2 ... sd t3` at the start | `...` in the prototype; `va_start(ap, last)` |

MIN and MAX are `((a) <= (b) ? (a) : (b))` and `((a) >= (b) ? (a) : (b))`. Evidence: `MIN(ry[0], MIN(ry[1], ry[2]))`,
`MIN(d, MAX(-d, p.x))` and `MIN(limit, *dst)` match in this form, and forms with the arms the other way round only match
where one side is a constant. The compiler puts a constant second, turns the condition when the constant would be the last arm, and
moves what follows the macro (`* 100.0f`, `- 0.8f`, `+ s`) into both arms, where it folds the constant one. That is where many
odd constants come from: 1.2125001f is `1.75f * 1.15f - 0.8f`. The draft moves them out again when the numbers fit, and marks
the rest `?? folded`.

### Conditional values

- `?:`, `&&`/`||` used as a value, `x / 8`, `x % 8` and a switch index live in extra stack slots that `show.py` doesn't list.
  A slot missing from the list of locals is one of these, not a missing local.
- `c ? a : b` stores `b` first when it is simple, then tests, then overwrites it with `a`. With a constant or a plain
  variable as `a`, the compiler turns it round: it tests `!c`, does `b` first and jumps to `a`.

### What the recorded lines settle

`match` checks all of this for a function whose bytes match, and prints a `structure:` line with the form that fits. It never
changes the verdict. `match -l` lists these notes for all files. `prototype:` (a call that had no prototype) and `layout:`
(statements that only share a line) need no change in a function that matches.
`show.py NAME` prints the records. `line 43 [41]` means that line 41 left a record but no code.

- **A declaration with an initial value.** After the prologue there are normally two records: the first declaration and the
  first statement. Only one there means that the line is both: `int flag = f(ai);`. Without parameters, the sign is a first
  statement on the line after the brace.
- **`for (;;)` or `while (1)`.** The jump back has the line of the head in a `for`, and of the closing brace in a `while`.
  When the compiler removed the jump back (the loop ends in a condition), a `for` leaves the line of its head after the loop,
  without code, and a `while` leaves nothing. An empty loop on one line can't be told apart.
- **An early `return` or an `else`.** Count the free lines after a block: each closing brace needs one. If there is no room, the block
  isn't closed there. The original has braces nearly everywhere, also around one statement (1,147 of 1,149 places below an `if`).
  An `if ... else` without braces shows: the jump over the `else` has no record. GsExecStoreImage has one.
- **`} else if`.** The second `if` is on the line right after the first one's last statement. With guard clauses there is a line
  for the brace in between. So a `return` with another `if` on the very next line is an `} else if`: 65 of 247 places.
- **The same line twice in a row** means that something between left no code: a `continue`, or an `if` with nothing in it.
- **A call without a prototype** leaves a record for the closing brace of its block, and marks it (see above). No form of an empty statement does.
  When the function matches, use the header's prototype all the same (AGENTS.md).
- **Inline functions** are emitted late. Order them by their lines, not by their addresses.

### Reading a draft

- `(char)` in `(p->flags & 0x10) == (char) (...)` isn't needed, and `!(x == 0.0f)` can be `x != 0.0f`. `--x != -1` is `x--`.

- `match -a NAME` prints the original's line number beside each of your statements: the quickest check of structure.
- `-1` stored in a colour byte is 255. `%s` with `&arr[i]` is usually the structure's first member, `arr[i].name`.
- `x0 * cs + x` can be written `x + x0 * cs`: a plain variable is fetched last. `s < 100 ? s < 0 ? 0 : s : 100` for an int is
  probably `MIN(100, MAX(0, s))`; try both orders. `(int)` in a float stored to a byte is needed.
- Three or four stores on one line are probably a macro. Enums in types.h cover most RenderWare arguments.

### Switches and copies

- The values of `switch` get their stack slots in the order in which the switches end. A slot out of order means that the nesting is
  wrong (render_raster: the switch ends before the code behind it, and each case ends in `continue`).
- `&a[i + n]` and `a + i + n` give different code: one load moves. Try both.
- A structure is copied with `ld/sd` only if its type is aligned to 8 or more, else with `ldl/ldr`.
- `(&p->color)->red` where `p->color.red` gives other code: a macro that takes the address (COLOR2INT, SET_VECTOR).
- An empty branch in a draft in front of an `else`, with a compare of doubles, is usually a plain `if`.
- **Swapped stack slots of two switches** mean that the switches stand one behind the other, not one in the other: the first one ends first and keeps the first slot (game_PlayBound).
- **`case N: break;`** can leave nothing but a wider range test, because the compiler merges it with its neighbours (GSND_PlayHolePre). The Japanese release still has the jumps,
  and its jump tables show such cases, too (GSND_JikkyoBound).

### Tables

- A table of a file that was declared as `name[]` has the record `ar1;0;-1` for its type, whatever its length. All 135 are written that way
  in src/. If ours then comes out too short (DECLARE), the original wrote the zeros at the end out: a closing 0, for example.
- `(&game->score)->point[0]`, as in ADVANTAGE_COURT(&game->score), and `game->score.point[0]` can be different code
  (game_SetServerAndReturner, game_PointProc).

### Local variables

- **`do { } while (0)` in a macro** leaves no code, but it keeps the compiler from moving the end of an outer loop in front of an inner loop's body
  (RwIm3DVertexSetRGBA in game_DrwSpecGround).
- When all loop variables rotate through several registers, and the debug info lists them before a local with a lower place on the stack, they
  were declared `register`. A `register` variable with a constant value leaves no debug record.
- **`register`.** When the debug info lists a local before others that have lower stack offsets, a whole group was declared
  `register`: k, s, scl, grav_k and bl_rs in BALL_MoveFast. Only one of them gets a register; the others go behind the ordinary locals.
- **`for (; x;)`** exists: the jump back has the line of the head, and there is nothing to step (ExAnimStop, RhSkinAnimStopAllAnims).
- **A draft's gotos** around a product may be `x * (c ? -1.0f : 1.0f) > 0.0f`: the compiler moves the product into both arms.

### Comparisons with a constant

- An `if` with an empty first arm and an `else` gives the code of the opposite condition. The lines tell them apart: a jump over the `else` with a
  record of its own, two or three lines after the test, proves the arm (game_AnmStatMove).
- A `switch` whose cases do nothing leaves a copy of its value and two compares without a branch after the second (game_MCprintSeq).
- An odd `case 0: default: break;` at the end of a draft's `switch` means that the original listed every case; an empty one leaves no code
  (game_MainPhysical, where the lines are a constant plus n).
- A text whose Shift-JIS form has a backslash as a second byte (ソ, 表) needs a second one in the source: `ソ\ポット` in game_wt.c.
- A constant of 0x80000000 is `-0.0f`. The drafts take it for a string.
- Where a folded constant is unclear, European Tennis Pro has a second set of bits: it cuts constants off instead of rounding them. So
  0.48000002 is `0.4f * 1.2f` and not a plain decimal (game_dat.c).
- For a float, `x < 0.0f ? 0 : 1` and `!(x < 0.0f)` are different code.
- A `switch` with one case and a default compares directly; others keep a copy of the value in a stack slot.
- A `switch` that seems to take the address of a temporary is a switch on a `?:` value: `switch (END_SIGN(plyr)) { case 1: ... case -1: ... }`.

- `x < 0.0f ? -1.0f : x > 0.0f ? 1.0f : 0.0f` in any folded form is `SIGN(x)`. `a < b ? a : b` for two variables is `MIN(b, a)`.
- The same code: `i < n + 1` and `n + 1 > i`; `if (a != 1 && a != 2) { continue; } b;` and `if (a == 1 || a == 2) { b; }`;
  `while ((x = f()) != 0)` and `while (1) { x = f(); if (!x) { break; } }`. `((x + 63) >> 6) << 6` is `((u_int) x + 63) / 64 * 64`.
- `x <= -1` gives `slti; beqz`, and `x < 0` gives `bgez`. The memory card's code uses the first (22 places).

### Assignments inside expressions

- The value of an assignment to a bit field is masked: `h = (s->field = x)` gives `x & 0xFFF`. An odd `& mask` points to one.
- `x = x` in a draft is an assignment used as a value: `if ((fd = sceOpen(...)) == -1)`.
- A chain such as `a.x = a.y = a.z = size` loads a plain variable once.

### Order of evaluation

Calls first. Then operands left to right, where a memory operand's address is computed in its turn but fetched when both sides
are ready; a plain variable is fetched last. `a > b` is compiled as `b < a` with a loaded first. For a commutative operator
the draft writes the operand whose address came first on the left.

### Declarations

- A parameter that lives after the locals on the stack, is never stored, or is fetched into its own register: the function is
  `inline` (only in movie/). At -O0 it isn't inlined, but its parameters start in registers.
- `static int t[] = { ... }` of at most 8 bytes is in .data, `t[2] = { ... }` in .sdata.
- Two variables of one name in one block: the inner block left no record. The draft gives each its own block.
- `static const T x[] = { ... }` is in .rodata.
- A variable with an initial value, `= 0` included, is written where it is defined: between the same two functions as its debug
  record, and in that order in .data and .sdata. One without a value comes at the end of the file, statics in the order of
  their first declarations. `match FILE.c` compares both (`VALUE`, `ORDER`).
- `i = j = 0` stores j first. Two zero stores on one line at the start of a function, in declaration order, are probably
  initialised declarations.
- A function that returns a structure of more than 8 bytes ends with `lw v0,home(fp)`; an early `return p;` copies and jumps there.
- Variables that share stack slots are in blocks one after the other. Slots of a closed block are reused in any order.
- A table switch needs five labels, where a range counts as two. With fewer in the code, there were labels that did nothing:
  game_IsMaleFaceChara has `case 8 ... 15: break;`.
- A structure member further on than its type needs: the type was aligned (sceMcTblGetDir, 64).

## GCC 2.9 at -O0, the compiler of the Japanese release

For `games/japan`. Written for the three older releases of Hard Hitter, which have 2.9-991111-01; this game's is a little older (games/japan/NOTES.md, "The compiler"). It leaves nothing out, so most of the questions above don't
arise. Found there by compiling small tests, and by what matched 4,847 functions.

| code | source |
|---|---|
| `b +2; nop` at the end of an arm | an `else`, also an empty one. The false branch lands behind that jump |
| the last arm of a switch without a jump | no `break;` there. `return x; break;` leaves both jumps |
| `b` over some code that nothing else reaches | `if (0) { ... }`; with a second jump behind it, `if (0) { ... } else { ... }`. Code behind `break;` or `return;`, or before the first `case`, stays as well |
| two jumps at the head of a loop | `while (1)`. `for (;;) { }` has none: only a few nops and the jump back |
| a value that stays in a register over several compares | `switch` |
| loads: a plain variable is loaded last | the order of the operands: `pow_base * (a + b)`, not `(a + b) * pow_base`; `8 + a - min`; `i - 1 - j` |
| `x` saved, then changed by one of two values | `x += v * (c ? -n : n)`, not `x += c ? -(v * n) : v * n` |
| the old value used after `+ 1` | `t = p->x++` |
| eight `ld`/`sd` pairs | one assignment of a MagMtx (in Hard Hitter, of any RwMatrix) |
| `lwl`/`lwr` | an assignment of a structure of 4 bytes |
| `fptodp` before a call; `mtc1` and `cvt.s.w` on its result | a call without a prototype |
| parameters that stay in registers | the function is `inline`. A wrong `inline` shows as another stack |

Found while matching Go Go Golf Japan (2026-12-24), each confirmed by a function that matches with it:

| code | source |
|---|---|
| `lw v0,x; andi v1,v0,1; bnez v1` | `if (x % 2 == 0)`; `x & 1` uses the registers the other way round |
| `slti v1,v0,0; beqz` | `x <= -1`; `x < 0` gives `bgez` |
| `lw v1,p; addiu v0,v1,-16; lw 0(v0)` | `*(T *) (p - 16)` with a byte pointer, or `*((T *) p - 4)`; `((T *) p)[-4]` gives `lui 0xffff; ori` |
| `lui 0xffff; ori 0xffc0` | `& 0xFFFFFFC0`; `& ~0x3F` gives `li -64` |
| one load of a pointer more than needed in front of `p->x += 1` | `p->x++;`, on floats, too |
| `b +2; nop; b back; nop` behind some stores | a macro with `do { } while (0)`: RwIm2DVertexSetIntRGBA, RwMatrixSetIdentity, RwV3dAddMacro, RwV3dSubMacro, RwV3dScaleMacro. RwV3dAdd, Sub, Scale and the RwIm3D macros have none |
| `sll 24; sra 24` or `& 0xFF` on a call's result | the callee's type is narrower than the header's says, or the caller casts |
| `addu v0,v1,v0` where ours has `addu v0,v0,v1` | another spelling of the index: `t[i]` or `*(t + i)`, or the table is declared `t[] = { ... }` and not `t[5]` |
| the operands are loaded in another order | another order in the source: `n - 1 - x` is not `n - (x + 1)`; a plain variable is loaded last |
| the last arm of a switch with a jump to the next instruction | it ends in `break;` |
| a structure copied with `ldl/ldr`, not `ld` | the address goes through a pointer to a type with less alignment: `v = *RwMatrixGetPos(m);` |
| a range test for two values, and a `b` in front of its target that nothing jumps to | two cases, each with only a `break;` (_MCprintSeq) |
| tests for cases that lead to the end, behind an arm that has no jump at its end | labels at the end of the switch without a statement: `case 2: case 3: }` (MemCardSystemSeq) |
| a member of a table entry with its offset in the load, `lw v1,1104(v0)` | the element's type is aligned to more than the member; report such a type |
| the address of a table on the stack is computed once more on the line of its declaration | `T x[] = { ... }`, not `T x[5]`; zeros at the end are written out |
| `addiu v0,x,-16; lw v1,a; addu v0,v1,v0` | `a - 16 + x`; `a + x - 16` and `a + (x - 16)` differ |
| a call of `fptosi` on a zero | `i = x = y = 0.0f` with an int i |
| `while (1)` with labels and gotos in a draft | `while (a && b)` |
| a constant in the middle or at the end of a sum | `a + C + b` compiles as `a + (b + C)`, and `a + (b + C)` as `(a + C) + b`: try both |
| the last case of a big switch without a jump | it falls into `default: break;` |
| a difference with a constant in it | `x - (y + n)` compiles as `(x - n) - y`, and `x - n - y` as `x - (y + n)` |
| a pointer plus a sum | `p += x + 1` and `p = p + x + 1` differ |
| `b +2; nop` on a line of its own, without a test | `if (0) { }`, or an empty `switch` |
| a `structure:` note that a part of an empty loop has a line of its own | the body was `{ ; }`: `while (!f()) { ; }` |
| `*(p + i + 1) = x` or `p[i + 1] = x` | the first loads p first, the second i |
| other stack slots | the scopes of the locals: a slot is used again once its block is closed |

- `& ~7` and `& 0xFFFFFFF8`, `!= -1` and `!= 0xFFFFFFFF`, `x / 2` and `x >> 1` on a `u_char` give different instructions here.
- `& 0xFF` or `& 0xFFFF` around a term of `INT2BCD` or `BCD2INT` in a draft is the narrow member itself. The macro gives the same code without a cast.
- `int t[] = { ... }` and `int t[16] = { ... }` use other registers.
- It rounds decimal constants to the nearest value. An expression of constants has a value of its own often enough: `4.115f + 1.37f` is 5.4849997, `30 / 1.2f` 24.999998,
  `9.8f / 60.0f / 60.0f` 0.0027222224. A number with seven or more digits that isn't in the data of a model or an animation is such an expression.
- The rule for empty tests: `rules` accepts them where the function matches. In Hard Hitter 2, 52 of them were taken out one by one; each time the instructions changed.
- An array of an aligned type isn't rounded up: `MagVec x[9]` takes 108 bytes, and 112 with 2.96.

## Compiler differences that no spelling fixes

- **Short loops.** Retail pads a loop without a call to 9 instructions, our cc1 to 7 (`while (1) { }`, `while (*reg & 0xF0) { }`).
  No option of cc1 and no spelling changes it, so `"loops"` in config/toolchain.json does. 23 drafts depend on it.
- **Float constants.** With the float workaround off 1,389 functions match, with it 1,748: **359 matching drafts depend on it**,
  none matches only without it.
