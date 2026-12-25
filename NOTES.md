# XGRA (USA): notes

What is said here is about this release, SLUS-20632. The prototype of 2002-09-23 has its own repository, https://github.com/lemiur/xgra-prototype-decomp, whose NOTES.md has what its asserts showed.

## Where it stands (2026-12-25)

**2,540 of 2,547 functions match** (1,037,248 of 1,050,044 bytes, 98.78%) and have no [match] finding. `compare.py`, `rules` and `build.py --types` (7,213 of 7,213 checks) end with exit code 0.

- **117 of the 124 files are complete,** texts and constants included; game.c and XG4Camera.c without the texts that no code reads ("Lost texts").
- **Seven functions are open,** one in each of the other files: see "The open functions".
- **The start:** 609 functions of the prototype's source (96,008 bytes) matched as they were, with only the asserts taken out and this release's types.
- **The machine drafts** (`tools/draft_measure.sh`) are made for unoptimised code. Of 2,547 only 21 match untouched, 176 bytes.
- **The 496 advisories of `rules`** are no mistakes of the match: 340 on names (R7: 307 of them are locals that neither debug info names), 54 on functions that stand in the order of the lines, not of the addresses (R15), 43 on the assembly for vector unit 0 (R18), and 59 others (R4, R6, R17, R25), most of them the places of
  `config/accepted.csv`, prototypes that the debug info gives without their `...`, and locals whose type isn't the recorded one.

### How far the checks can be trusted

- **What is compared:** every instruction, and every address by what it points at. Optimised code mixes the two halves of several addresses, and shares a low half between paths, so `match` and `compare.py` pair the halves by symbol
  and register. A half that can't be paired counts as a mistake.
- **Addresses** (2026-12-25, with a test script that isn't in this repository): each of the 23,841 addresses in the matching functions was changed in the original, one at a time. `compare.py` noticed all but 14. In those the other address holds the same: FLT_MAX beside another
  FLT_MAX, an empty text beside a zero or in memory without contents.
- **Planted mistakes** (`build/bin/mutate -s src -n 1 -r 20261225`, on the final source): 1,635 of the 1,761 changes compile, and `match` noticed all but 6. The round before it, when six macros and constants of ours were still
  plain numbers and tests, changed other places: 1,528 of 1,785 compile, 8 unnoticed. None of these is a hole:

  | place | change | why it can't be seen |
  |---|---|---|
  | Col_PtInTriProjection | `sVec2 v[3]` to `[4]` | the local array grows within its padding |
  | InputPadClearHits | `gInputPad[0]` to `[1]` | inside `sizeof` |
  | XRenderBuildTextureMatrixForTexGen, XRenderGetModelViewMat, XLoadIdentity | the cast `float (*)[4]` to `[5]` | the size in a pointer cast that nothing indexes |
  | PhysicsUpdateControls | `/ 127.0f` in its last place | the reciprocal rounds to the same float |
  | ControlsDebugInfo | `raws < 0` to `<= 0` | what it sets is never read: the line that used it isn't in the release. Without the two tests 16 of 153 instructions differ, in their registers |
  | GameLoop | `FontSetResidentFont(1)` to 2 | stands in a branch that is never taken; only its texts are left ("Lost texts") |
  | XG4CameraParticleClip | `case 0` and `case 1` exchanged | the arms are equal |
  | ShowSplashScreen | `0.0f` | stands behind a `return` ("Odd forms", 5) |

  Two earlier rounds (seeds 71 and 72, when 2,368 functions matched): 3,234 changes, 16 unnoticed, of the same kinds, and two `case`s with equal arms.
- **The self-test** (its examples aren't in this repository): 23 right answers accepted and 54 mistakes reported by both programs, 242 findings of `rules` in its examples, and 40 mistakes planted in a copy of this project (an invented inline function, a function's own
  assembly moved into one, a macro at another place, a text with one letter changed and the like), all as expected.
- **What a match doesn't prove:** the form of the source where several forms give the same code. `match -l` prints where the records suggest another one: 5,197 `structure:` notes in 739 functions and 1,552 `layout:` notes in 354. For 895 functions, most of them small, it
  can't make this comparison.

## The compiler

**SN ProDG `ee-gcc2.95.3-114` with its own assembler (`ps2eeas.exe`), `-O2 -g -G8 -ffast-math`**, one setting for all files. The prototype was built by the same compiler with `-O0`.

The prototype's source, with its asserts taken out, compiled with this release's types: 960 functions that compile (2026-12-25, before the work began).

| compiler | assembler | flags | functions that match, addresses included |
|---|---|---|---|
| **2.95.3-114** | **ps2eeas** | **-O2 -G8 -ffast-math** | **530** |
| 2.95.3-114 | ps2eeas | -O2 -G8 | 520 |
| 2.95.2-273a | of 114 | -O2 -G8 | 518 |
| 2.95.3-114 | ps2eeas | -O2 -G0 | 482 |
| 2.95.3-114 | as.exe | -O2 -G8 | 438 |
| 2.95.3-114 | ps2eeas | -O3 -G8 | 437 |
| 2.95.3-136 | of 114 | -O2 -G8 | 266 |
| 2.95.3-114 | ps2eeas | -O1 -G8 | 123 |

- **-ffast-math:** eleven functions in six files match only with it (FeckLibRenderLERPFeckObject and its like, XLight, Enter2DMode, VeffectTypeSpriteMultiUpdate). `sqrtf` and `fabsf` are single instructions in every file. Only
  XRotate matched without it and not with it; written differently it matches as well.
- **114 against 273a:** the same two functions as in the first trial, PCFileSeek and DebugFrontEnd_SetMode, both for 114. 273a is no better anywhere.
- **-fcommon:** many globals are recorded in several files, each at one address. With `-fno-common` nothing else changes, but 201 variables are in the wrong place.
- **No file has other flags,** and there are no workarounds in the compiler.

`docs/idioms.md` has in its first section what this compiler makes of C.

## What differs from the prototype

- **Optimised,** and the functions of the headers are inlined: only XG4ColChecksum has copies of its own (six).
- **Half of the code is new:** 1,350 functions have a namesake in the prototype, and many of these differ in earnest; 1,197 (461,152 bytes) have none, most of them in hud.c, XAI.c, sound.c, cycle.c, frontend.c, weather.c and veffect.c. 493 names of the
  prototype are gone.
- **New files:** the film player MpegStr (from Sony's sample code) beside FMV, the sound driver's ps2_snd.c, weather.c and DaveWeather.c, object.c, cardsys.c, Criteria.c (what a race asks for), bikeselect.c, soundbarrier.c, attractmode.c, popupchar.c,
  fecharanim.c, anim_scene.c and libscedemo.c. **Gone:** cloth.c, worldboids.c and camera.c (XG4Camera.c does its work); XG4Col.c and XG4ColCore.c have replaced ColX_OLD.c and xg4colworld.c.
- **The asserts are gone.** UAssert and UAssertText are there, but nothing calls them, and no text of an assert is in the executable. Where the prototype has asserts, no test and no line of code is left. `printf` and `DebugPrintf` are still there: 104 calls of
  DebugPrintf (73 in the prototype).
- **Seven lone instructions `break 1`** (GameLoadCoreRes, StreamOpenFromBank, XG4ColLevelInit five times) are not from asserts, which called UAssert first.
- **Constants with another value:** LANGUAGE_JAPANESE is 5 (4 there), because MBSToUnicodeChar compares with 5. VEFFECT_POOL_MAX is 2000 (480 there): in the prototype VeffectInit makes both pools with the number that its assert names, here with 2000.
- **Unfinished things that were taken out leave traces:** loops without contents (ControlsDebugInfo), and empty tests ("In `src/`, but worth a look").

## Odd forms

Each stands only at the places listed, because the original's code shows it there. AGENTS.md has the rules. Every function named here matches.

| # | what | functions | evidence |
|---|---|---|---|
| 1 | `volatile` for cycleCountLo, cycleCountHi (gettime_ps2.c) | GetCPUTicks, CycleAlarmCallback | cycleCountLo is loaded at 1BF5B4 and again at 1BF5C8, and the code jumps back while the two differ. Without it 12 of 34 and 7 of 29 instructions differ |
| | VoBuf.write, VoBuf.count | voBufCreate, voBufReset, voBufIncCount, voBufGetTag, voBufDecCount, videoDecMain | videoDecMain waits in a loop that loads `count` each time (208800 to 208818); voBufDecCount loads it for the test and again for the `--` (208408, 208414) |
| | isCountVblank, vblankCount, oddeven, handler_error (disp.c) | vblankHandler, startDisplay | handler_error is stored at 207700 and loaded by the next instruction; oddeven is loaded again for the second test (207794, 2077DC). MTV Music Generator 2 has the same sample code of Sony's with the same `volatile oddeven` |
| 2 | assembly for vector unit 0 in a .c file | VfxRandom, VfxVu0_random_init, VfxVu0RenderBill, VfxVu0DistortBill, VfxVu0Blur (DaveWeather.c) | nothing but such instructions, which C can't give, on one line of the C file |
| | the same in an inline function of the .c file | _BikeShieldUpdate with BikeShieldMorphRow (our name) | the inner loop has 26 such instructions, all of line 248 of cycle.c, in a block with the parameters pVertices and pSize. The function's own lines are 5468 to 5682. Written straight into the loop, 10 instructions differ |
| 3 | GET_FPU_STATE, SET_FPU_STATE | DebugCheckFPUState | `cfc1 s0,$31` (1B1E2C) and `ctc1 s0,$31` (1B1E94) |
| 4 | a local that is set and never read | LevelLoad, LevelFree (pCoreRes), FeckLibAddMenu (pRes), CycleVeffectTyreMarks (forwardSpeed), CycleVeffectUpdate (currentSpeed), VeffectTypeGlowSprite (wd, ht) | `config/accepted.csv`. Without it 27 of 69, 15 of 41, 17 of 97, 27 of 170, 44 of 421 and 186 of 559 instructions differ |
| 5 | an empty macro, LOST_MACRO | XG4ColDEBUGDrawColPolys, XG4CameraSetDefaults (four times), VeffectPolySetup | the same file. Without it 17 of 239, 63 of 74 and 2 of 303 differ |
| | an empty `if` | XTexEnsureResident, HudDrawHZ_RacePosLineRes, VeffectTypeSpriteMulti | the same file. Without it 17 of 345, 27 of 265 and 9 of 698 differ |
| | code behind a `return` | ShowSplashScreen | the same file. Without it the function would have 2 instructions in place of 4 |
| 6 | the colour byte macros on a u32 | FeckLibRenderOptionColour (colour, colour2, newColour) | the records say u32; sFeckColour is a typedef of it |
| 7 | texts that no code reads | game.c, XG4Camera.c | see "Lost texts" |
| 8 | the COLOUR macros of `include/library.h` | MyRenderText and FeckLibRender.c | they are the prototype's |
| 9 | two `if`s that set speedScale, which is set again before anything reads it | CycleRenderBikeWithSusp | the loads at 110590 and 110594 (line 7845) have no reader, and an empty record of line 7853 stands where the second `if` is. Without both 22 of 847 differ, without the second one 18 |

- **LOST_MACRO in XG4CameraSetDefaults:** the records have four empty blocks there, each with a local. The macro has no local, so our object has the same instructions but not the four blocks.
- **HudDrawHZ_RacePosLineRes:** a statement is missing there, and the empty test on the number of human players is our guess at it. The address of gGameVar is worked out on a line of its own, 3249, and nothing in front of the loop uses it. An unread local gives the
  same bytes, and so does `width / numHumanPlayers`. The banner of the function says so.
- **VeffectTypeSpriteMulti:** only `mtc1 zero,f20` on a line of its own (6037, 158C40) is left of the test. The prototype has it at this place, empty as well.
- **CycleRenderBikeWithSusp:** the prototype's CycleRenderBike has the same lines and uses the value. The bytes don't show the values (1.0f, physics.speed); they come from the prototype. `rules` doesn't notice this kind of statement, so `config/accepted.csv` has no row for it.
- **CycleVeffectUpdate:** what its last `else` set isn't known; `currentSpeed = 0.0f` is a guess, and a comment says so.
- **How `rules` checks this:** `config/accepted.csv` is no list of excuses. Each time, `rules` compiles the function with and without the form, and reports it unless the first matches and the second has other instructions. An entry
  that nothing needs is reported too.

## The open functions

`notes/open/NAME.c` has the best version of each, with everything that was tried.

| function | bytes that differ from the original | why it stays open |
|---|---|---|
| AnimObjRender (Anim_obj.c) | 17 of 163 instructions | a test that left no instruction is missing between lines 157 and 180. With a guess at it 3 differ. No form matches |
| BikeSelectUpdate (bikeselect.c) | 79 of 261 | line 340 makes its address from gBikeSelectVar, not from the player's pointer, and so $s0 to $s3 come in another order. With a guessed test in front of it 62 differ. No form matches |
| CycleStatusInit (cycle.c) | 4 of 158 | shieldMaxMod is in $f3, not in $f2; about 150 forms tried |
| XRenderObject (xrender_ps2.c) | 13 of 1,881 | the order of the same instructions at the ends of the three copies of XRenderSetupPass; about 40 forms tried |
| FrontEndRender (frontend.c) | none, or 13 of 147 without the guess | something on line 1359 tested two members of gGameVar and left only the address. Any two members match, so an empty `if` with two of them would be invented |
| RaceLogicProgress (racelogic.c) | none, or 16 of 107 without the guess | a statement on line 1384 read a member of gScriptVar.pGameVarStruct into a local that nothing reads. CurrentRace matches, and so does GameMode |
| VptInstancesAdd (vpt.c) | 9 of 482, two stack slots exchanged | matches with five to ten more statements that leave no code, for example `= NULL` at the declarations of the pointers. Nothing shows which they were |

The last three stay open because the code shows that something stood there, but not what.

## Lost texts

`config/lost_texts.csv` lists texts of the original that no code reads. `compare.py` demands each of them at its address and every other byte as well, and counts the two files without them.

- **game.c, eighteen names of timers,** "Animated Objects" to "Whole Frame", one behind the other at 261D10 to 261E57. They may come from ordinary source: the records of GameLoop have eighteen empty blocks in front of DebugFrontEndActivate (1223F4), one for
  each text. Eighteen calls of an inline function without effect, with the number and the name of a timer, give the same instructions, eighteen blocks at the same place and all texts. The function's name and what it did aren't known, so this wasn't done.
- **XG4Camera.c:** "upward ahead\n" (2651C8).
- **Not lost:** eight more texts of game.c ("Pre-Race Screen" to "(Streaming in main SBB for level %d)") are in the prototype's GameLoop, in the branches for `bDemoLoadingScreen == false`, and that local is always true. With these branches in `src/`
  GameLoop matches and the texts stand where the original has them. Only the texts prove the branches; their colours and positions are the prototype's.

## The source

- **Lines of headers.** The debug info gives each instruction its source line, also in a header. In a function that matches, instruction N of our object and of the original are the same, so our header's function and the
  original's line belong together: `tools/inlines.py` makes `config/inlines.csv` from that. It names the inlined functions in `show.py`, and it is the proof for instructions of vector unit 0 in them (`rules`, R18). 199 inline functions; for nine of a .c file the
  lines don't prove that the original had them (the tool lists them).
- **Constants.** The original's names are known only where an assert of the prototype has one. For the rest, `include/names.h` has names of ours: weapons and power-ups, kinds of shot, objects, visual effects with their parents and flags, the bikes' and the AI's flags, the
  flags of the AI's nodes, the tasks of a race, kinds of ground, particles, changed render states, film decoders, steps of the memory card, flags of the menus, commands for the sound driver and calls to the stream driver. Each group says what proves it. A number whose
  meaning isn't shown is still a number, among them: the user masks of DebugPrintf (0x80000000 only in memcard_ps2.c, 0x40000 in race code), `fireRequest`, `targetMode`, `podMode` and `podType` of weapons, a veffect's parent type 3, miscFlags and animFlags of particles, menu numbers.
- **Macros and constants of ours**, besides those from the prototype. The first four stand for the literal, which is in the code; no name of the original's is known.

  | name | for | where |
  |---|---|---|
  | PI (library.h) | `3.1415927f` | 20 lines of cycle.c, DaveWeather.c, Player.c and veffect.c, and the macros for degrees. Player.c's `3.14159265358979323846` is a double and stays |
  | RADIANS_PER_DEGREE (library.h) | `0.017453292f` | 6 lines of particle.c, xcamera_ps2.c, xmath_ps2.c and DaveWeather.c. DEG2RAD(1.0f) and ONE_DEGREE give one bit more (tried in XRotate) |
  | FRAME_TIME_US (names.h) | `16675` | 7 lines of game.c, weapon.c and XG4Camera.c |
  | BIKE_WHEEL_RADIUS (names.h) | `0.426209f` | 14 lines of cycle.c and physics.c; PhysicsKeepWheelAboveGround has the recorded local wheelRadius for it |
  | SND_BUFFER_FULL() (library.h) | the test at the top of 40 functions | ps2_snd.c |
  | ANY_PAD_HIT(button) (library.h) | 22 tests of the four pads | cardsys.c. MyInputPadIsButtonHit (frontend.c) and InputPadScriptFn.c have the same test written out |
- **XG4FONTS.c** is a resource file as a C array, and only that. Its contents aren't source, so `tools/extract.py` writes them to `include/xg4fonts_data.h` from the executable (`CONTENTS`), and git ignores that file. `compare.py` compares them like any other constant.
- **Sony's names** in `include/library.h` (SCE_, sceMc, scePad, rSd, SD_, the SCE_GIF and SCE_GS macros) are from general knowledge; no header of Sony's was at hand. The values for the memory card, the pads, the disc and the sound library agree with the headers of the free ps2sdk; the others weren't compared with anything.

## In `src/`, but worth a look

These pass the rules. The form is the only one found that matches, and the code or the records speak for it, but not a name or a text.

- **MpegAddTextureMovie, ParticleSystemUpdateGeneric (two), WeaponAmmoTest:** an empty `if`. The original has the tests themselves (for example `c.ole.s; bc1fl`, lines 3052 and 3059).
- **ParticleSystemInitGeneric, XAI_RenderTrackSplits:** calls whose result nothing uses; the calls are in the code. **ParticleSystemRenderGeneric:** `if (miscFlags & 0x400)` with two equal arms; the test is in the code.
- **GameLoadCoreRes, StreamOpenFromBank, XG4ColLevelInit:** `__asm__("break 1")`, seven in all; the instructions are there. **PhysicsBikeBikeCollisions:** `sphereA = sphereB = 3; break;` ends the loops; without it 63 differ.
- **gPlayerVar** is `const` outside Player.c (`CONST_ELSEWHERE` in `tools/extract.py`): loops there read numPlayers once although they call functions.
- **WorldRenderProcess:** a local `pWorldRender` that isn't recorded. The `lui` on line 943, among the declarations, shows it; which accesses go through it was found by trying.
- **SoundProcessTrigger:** all four s32 locals start with 0. The evidence is indirect: a constant leaves a loop only when the loop is small enough.
- **RaceLogicCheckEndCondition** calls `ReplaySaveResult(pCycle->cycleNo)`, though that function has no parameter: its header must have declared it with empty brackets (`NO_PROTOTYPE` in `tools/extract.py`).
- **XAI_CheckFocusFlaggedNode:** `if (node_count > 0) { j = 0; do { } while (j < node_count); }`; each `for` that was tried differs in 17 registers.
- **WeaponControlCannon:** the constant 119.94002 is written `1000000.0f / FRAME_TIME_US * 2.0f`, with the time of a frame that game.c has.

## Mistakes of the original

`// BUG:` marks them in `src/`, over a hundred places (`grep -rn "BUG:" src`). They are read from the code, not seen in the running game. Some that matter:

- **Weapons:** the lock on objects and turrets uses `continue` without moving on when a wall is in between, so it stays at that one; another loop does so when a turret is too far away (weapon.c). WeaponHeatseekerFinalise sorts the distances but not the targets. The mode "most nearly straight ahead" asks whether the shooter is alive, not the target.
- **AI:** three functions clear the front wheel's contact twice and leave the rear wheel's (cycle.c, XAI.c). XAI.c works out baseVel from lastPos, which it has set to the same place just before, so it is always 0.
- **Memory:** MemFragPoolCreate's maxFrags is no limit, because nothing counts fragsUsed. Res.c frees a block through a wrong pointer and, after an error, once more.
- **Effects:** particle.c tests the array `render` in place of `render[cameraNum]`, which is always true (seven places). A glow goes out at once in place of fading, since a factor from 0 to 1 is cast to int (veffect.c).
- **Films:** Mpeg.c waits for `interruptPending` in a loop that loads it once, so it never ends if the picture isn't ready.
- **Sound:** without a free source ps2_snd.c changes the word in front of its table. A trigger is never sorted out by its distance (sound.c).
- **Menus and pads:** the stick can't move up in one menu of cardsys.c, a script function meant for the spacing of a font sets its width, and logitech_ps2.c lets go of the spring twice and never of the constant force.

## Not checked

- **The game was never run.** Comments that say what something is for, the names of ours and the mistakes of the original come from reading the code.
- The `structure:` and `layout:` notes of `match` on matching functions were not settled one by one.
- 92 variables stand at another place in their file than in the original: 71 in cycle.c, where all that have a value stand in one block at the top, and 21 in FeckLibRender.c. Four of FeckLibInput.c have `= 0`, which the records don't show, but without
  it five functions differ. No byte depends on the places.
- Locals that the records don't name have names of ours or the prototype's. These 307 advisories (R7), and those on the order of functions and on assembly (R15, R18), were sorted by kind, not read one by one; the others were read.
- The prototypes of Sony's and Logitech's functions in `include/library.h` are from general knowledge. The calls confirm how many parameters there are and which are floats, nothing more.
- `match` compares a text only up to its first zero byte. `compare.py` sees the rest (its CONSTANTS lines).

**For the prototype's open functions** three things that hold here may be worth a try there: a dead initialiser at the pointers of VptInstancesAdd, the order `vuaddr | (recvQwc << 16) | 0x60000000 | format` in XDMAAddRefUnpack, and the braces around the block locals in
ParticleSystemUpdateGeneric and ParticleSystemRenderGeneric.
