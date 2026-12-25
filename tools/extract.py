"""Generate the project's shared headers and function list from the debug info of the release's executable (config/game.json).

  include/types.h       every type the game's own files use, once each
  include/functions.h   prototypes of the game's global functions; it includes library.h, which is written by hand
  include/globals.h     extern declarations of the game's global variables
  config/functions.csv  every game function: address, size, file, static, name, prototype, and the header that defines an inline one
  config/headers.csv    the inline functions of each header, in its order
  config/variables.csv  every game variable, file statics included: address, size, file, static, name, declaration
  config/header_lines.csv, prototype_locals.csv  see release_tables()
  config/symbols.csv    every symbol in the executable, for naming what a relocation points at
  include/*_data.h      the contents of a variable that is a picture or the like, not source (CONTENTS). They are the game's own, so git leaves these files out
  build/check_types.c   compile-time proof that each struct has its original size and offsets

These are generated: change this script, not the files."""
import csv
import json
import os
import re
import struct
import sys
import textwrap

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import build
import stabs

ROOT = build.ROOT
with open(os.path.join(ROOT, "config", "game.json"), encoding="utf-8") as _f:
    _game = json.load(_f)
    EXE = _game["exe"]
SIZE = {"char": 1, "signed char": 1, "unsigned char": 1, "short int": 2, "short unsigned int": 2, "int": 4, "unsigned int": 4,
        "float": 4, "long int": 8, "long unsigned int": 8, "long long int": 8, "long long unsigned int": 8, "double": 8,
        "long double": 8}
QUAD = {"long128": "int", "u_long128": "unsigned int"}
IDENT = re.compile(r"[A-Za-z_]\w*$")
# The debug info doesn't record `volatile`. (type, member): the note types.h prints. An entry is a judgement, so it needs evidence (AGENTS.md, R17).
VOLATILE = {
    ("VoBuf", "write"): "vblankHandler, an interrupt handler, reads it (voBufGetTag); voBufReset stores it behind count, in the order of the lines, and leaves the slot of its jump empty",
    ("VoBuf", "count"): "handler_endimage, an interrupt handler, counts it down, and videoDecMain waits for that in a loop that loads it each time",
}
# The same for global variables: {name: the note globals.h prints}. A static variable has its note at its definition.
_VBLANK = "changed by vblankHandler, an interrupt handler"
VOLATILE_GLOBALS = {
    "isCountVblank": "read by vblankHandler, an interrupt handler; startDisplay stores it in front of vblankCount, in the order of the lines",
    "vblankCount": f"{_VBLANK}; startDisplay stores it behind isCountVblank, in the order of the lines",
    "oddeven": f"{_VBLANK}, which loads it again for its second test, though nothing between the two can change it",
    "handler_error": f"{_VBLANK}, which stores it and loads it again at once, for its test",
}
# The debug info doesn't record `const` either. A global that its own file changes, but that the original's header declared const for all the others:
# {name: (the macro that its own file defines before its includes, the note globals.h prints)}. An entry needs evidence: a loop that calls functions
# and yet reads the variable only once, for example.
CONST_ELSEWHERE = {"gPlayerVar": ("PLAYER_C", "const outside Player.c: loops there read numPlayers once, though they call functions (PickupProcessAll, WeaponLev_GunturretAim)")}
# A constant of up to 8 bytes is in .sdata like a variable, so the section doesn't show it. An entry needs evidence: the code has the value in its instructions
# and never reads the variable.
CONST_SMALL = {"pureGreen", "pureRed", "pureBlue", "stepGreen", "stepRed", "stepBlue"}          # ReportGameTimers
# Alignments that no offset in a type proves, {name: alignment}: the code copies such a structure with ld/sd or lq/sq, not with ldl/ldr. An entry needs
# evidence. tools/game.h (game_alignment) has the same list for the C tools.
# Sony's libvu0.h aligns its vectors. XMathInit adds the offset of a matrix element last, which the compiler does only when the type has more than the element's alignment.
# So does eestruct.h the GIF tag, and libgraph.h the drawing environment: XSetRenderTarget clears a tag with one sq and copies an environment with lq and sq.
ALIGNED = {"sceVu0FVECTOR": 16, "sceVu0IVECTOR": 16, "sceVu0FMATRIX": 16, "sceGifTag": 16, "sceGsDrawEnv1": 16}
# Variables whose contents are a file of the game's, which the original's tools wrote out as C: {name: the file for the numbers}. The source includes it.
CONTENTS = {"XG4FONTSData": "include/xg4fonts_data.h"}                                          # XG4FONTS.c, the fonts of FontLoadResidentFontsFromC
# The debug info doesn't record the parameters of a function type. An entry needs evidence: a call through one that passes a float as
# a float, not as a double, for example. (type name: declaration)
FUNCTION_TYPES = {"fnResConstructDaemon": "void *fnResConstructDaemon(u32 *pResource)"}
# The same for a pointer that is a member and has no type name. (type, member): (parameters, the evidence that types.h prints)
_PASSES_TIME = "every function put in it takes `u32 time`"
FUNCTION_MEMBERS = {(f"_{t}", m): (f"struct _{t} *, u32", _PASSES_TIME) for t, m in (
    ("sWeaponSub", "pControlFn"), ("sWeaponSub", "pSetupFn"), ("sWeapon", "pSetupFn"), ("sWeapon", "pControlFn"), ("sWeapon", "pTerminateFn"),
    ("sVControl", "pSetupFn"), ("sVControl", "pControlFn"), ("sVControl", "pTerminateFn"))}
FUNCTION_MEMBERS["_sDebugMenuItem", "pFn"] = ("f32", "a call through it passes the value as a float")
# Arrays of at most 8 bytes that the original's headers declared without a size: the other files build the address with lui and addiu, not from $gp, and use its upper half
# again (ScriptFnPadIsFireButtonHit). The debug info of a file that only uses a variable doesn't show how it was declared.
UNSIZED = ("gInputPadMapping",)
# Functions that the original's header declared with empty parentheses, which is no prototype. An entry needs evidence: a call that passes more or fewer values than the function has parameters.
# RaceLogicCheckEndCondition has `lw a0,0(s0)` (pCycle->cycleNo) for ReplaySaveResult. The call's block has no record of its own, so it wasn't an implicit declaration.
# HudInit has `move a1,zero` and `move a2,zero` (126BB0, 126BB8) for XAI_GetBestLapTime, whose record has one parameter; no record of the call's block either.
# HudRender (line 8821, 130F40) sets only $a0 for CriteriaComplete, whose record has three parameters; no record of the call's block either. The fifteen other calls, in Criteria.c behind
# the definition, set all three.
NO_PROTOTYPE = ("ReplaySaveResult", "XAI_GetBestLapTime", "CriteriaComplete")
# Types that types.h does without: GCC's own, and a private one of the C library, of which six files have a version with a 64-bit ULong
LEFT_OUT = ("__gnuc_va_list", "_Bigint", "ULong")
NOTE = f"// Generated by tools/extract.py from the debug info in {EXE}. Do not edit.\n"


class Header:
    def __init__(self):
        self.defs = {}            # ("tag" | "typedef", name) -> (Types, node)
        self.done, self.out, self.checks = set(), [], []
        self.align = {("typedef", name): a for name, a in ALIGNED.items()}
        self.seen = {}            # ("tag" | "typedef", name) -> {its struct body: [(file, Types, node)]}
        self.own, self.own_out = {}, []            # file -> names it defines differently from types.h

    def add(self, src, ty):
        for num, (kind, name) in ty.name.items():
            if IDENT.match(name) and num in ty.t and name not in stabs.PRIM and name not in LEFT_OUT:
                base = self.base(ty, ty.t[num])
                body = ty.body(base) if base[0] in ("struct", "union") else ""
                self.seen.setdefault((kind, name), {}).setdefault(body, []).append((src, ty, ("ref", num)))

    @staticmethod
    def base(ty, node):
        """the type behind numbers that have no name of their own"""
        while node[0] == "ref" and node[1] not in ty.name and node[1] in ty.t:
            node = ty.t[node[1]]
        return node

    def choose(self):
        """One definition per name: the one most files use. Structs of one name that differ, with one file each, stay
        out of types.h altogether; those files define their own."""
        for key, bodies in self.seen.items():
            best = max(bodies.values(), key=lambda users: len({u[0] for u in users}))
            alone = len({b for b in bodies if b}) > 1 and len({u[0] for u in best}) == 1
            if not alone:
                self.defs[key] = best[0][1:]
            for body, users in bodies.items():
                if body and len(bodies) > 1 and (alone or users is not best):
                    for src, ty, ref in users:
                        self.own.setdefault(src, {})[key[1]] = (ty, ref)
            if alone:
                self.out.append(f"// {key[1]}: differs between {' and '.join(sorted(self.own_files(key[1])))}, so each defines its own")

    def own_files(self, name):
        return [src for src, names in self.own.items() if name in names]

    def emit_own(self):
        """The types only one file has, under a name of their own, for the layout check"""
        for src, names in self.own.items():
            for name, (ty, ref) in names.items():
                base = self.base(ty, ty.t[ref[1]])
                self.complete(ty, base)
                spelled = f"{name}_{os.path.basename(src)[:-2]}"
                self.own_out.append(f"typedef {base[0]} {self.record(ty, base, ('typedef', spelled))} {spelled};")
                self.check(ty, spelled, base)

    # -- natural size and alignment as this compiler lays things out
    def layout(self, ty, node):
        k = node[0]
        if k == "ref":
            kind, name = ty.name.get(node[1], (None, None))
            if name in SIZE:
                return SIZE[name], SIZE[name]
            if name in QUAD:
                return 16, 16
            key = (kind, name)
            if key in self.align:
                return self.layout(ty, ty.t[node[1]])[0], self.align[key]
            return self.layout(ty, ty.t.get(node[1], ("void",)))
        if k in ("ptr", "enum"):
            return 4, 4
        if k in ("const", "volatile"):
            return self.layout(ty, node[1])
        if k == "array":
            s, a = self.layout(ty, node[2])
            return s * node[1], a
        if k == "xref":
            word = ("tag", node[2])
            if word in self.defs:
                t2, n2 = self.defs[word]
                return self.layout(t2, n2)
        if k in ("struct", "union"):
            return node[1], max([self.field_align(ty, f) for f in node[2]] + [1])
        return 4, 4

    def field_align(self, ty, f):
        return self.layout(ty, f[1])[1]

    def record(self, ty, node, key):
        """The struct body, with an alignment attribute where the recorded offsets prove one."""
        end, attr, attrs = 0, 1, {}
        if node[0] == "struct":
            for i, (n, typ, off, bits) in enumerate(node[2]):
                size, al = self.layout(ty, typ)
                if off % 8 == 0 and bits == size * 8:
                    want = off // 8
                    have = (end + al - 1) // al * al
                    if want != have:
                        a = next((x for x in (8, 16, 32, 64, 128) if (end + x - 1) // x * x == want), None)
                        if a:
                            attr = max(attr, a)
                            attrs[i] = f" __attribute__((aligned({a})))"
                end = max(end, (off + bits + 7) // 8)
            al = max([self.field_align(ty, f) for f in node[2]] + [attr, 1])
            tail = ""
            if (end + al - 1) // al * al != node[1]:
                a = next((x for x in (8, 16, 32, 64, 128) if (end + x - 1) // x * x == node[1]), None)
                if a:
                    tail, attr = f" __attribute__((aligned({a})))", max(attr, a)
                tail = f" __attribute__((aligned({attr})))"
            if max(al, attr) > 8:
                self.align[key] = max(al, attr)
            return ty.body(node, attrs=attrs) + tail
        return ty.body(node)

    @staticmethod
    def add_volatile(name, body):
        for (owner, member), why in VOLATILE.items():
            if owner == name:
                body, n = re.subn(rf"^    (\S.*\b{member};) *(// 0x\w+)$",
                                  lambda m: f"    // volatile: {why}\n{'    volatile ' + m[1]:<52}{m[2]}", body, flags=re.M)
                assert n == 1, (owner, member)
        return body

    @staticmethod
    def add_parameters(name, body):
        for (owner, member), (params, why) in FUNCTION_MEMBERS.items():
            if owner == name:
                body, n = re.subn(rf"^    (\S.*\(\*{member}\))\(\); *(// 0x\w+)$",
                                  lambda m: f"{'    ' + m[1] + '(' + params + ');':<52}{m[2]}, {why}", body, flags=re.M)
                assert n == 1, (owner, member)
        return body

    def complete(self, ty, node):
        """Emit whatever must be complete before `node` can be used by value."""
        used = set()
        ty.decl(node, "x", used) if node[0] not in ("struct", "union") else ty.body(node, used)
        for kind, name, by_value in sorted(used):
            if (kind, name) in self.defs:
                self.emit((kind, name), by_value)

    def emit(self, key, by_value=True):
        ty, ref = self.defs[key]
        kind, name = key
        node = ty.t[ref[1]]
        if kind == "typedef":
            if key not in self.done:
                self.done.add(key)
                if name in QUAD:
                    self.out.append(f"typedef {QUAD[name]} {name} __attribute__((mode(TI)));")
                    return
                base = node
                while base[0] == "ref" and base[1] not in ty.name and base[1] in ty.t:      # typedef of an unnamed type
                    base = ty.t[base[1]]
                if base[0] in ("struct", "union"):
                    self.complete(ty, base)
                    aligned = f" __attribute__((aligned({ALIGNED[name]})))" if name in ALIGNED else ""
                    self.out.append(f"typedef {base[0]} {self.add_volatile(name, self.record(ty, base, key))} {name}{aligned};    // 0x{base[1]:X} bytes")
                    self.check(ty, name, base)
                    return
                if not (base[0] == "ref" and ty.name.get(base[1], ("", ""))[0] == "tag"):
                    self.complete(ty, base)
                text = ty.decl(base, name)
                text = FUNCTION_TYPES.get(name, text)
                if name in ALIGNED:
                    self.align[key] = ALIGNED[name]
                    text += f" __attribute__((aligned({ALIGNED[name]})))"
                if text != f"{name} {name}":
                    self.out.append(f"typedef {text};")
            if by_value and node[0] == "ref":
                k2 = ty.name.get(node[1])
                if k2 and k2 in self.defs:
                    self.emit(k2, True)
        elif by_value and key not in self.done:
            self.done.add(key)
            if node[0] == "enum":
                vals = ",\n".join(f"    {n} = {v}" for n, v in node[1])
                self.out.append(f"enum {name} {{\n{vals}\n}};")
            elif node[0] in ("struct", "union"):
                self.complete(ty, node)
                self.out.append(f"{node[0]} {name} {self.add_parameters(name, self.record(ty, node, key))};    // 0x{node[1]:X} bytes")
                self.check(ty, f"{node[0]} {name}", node)

    def check(self, ty, spelled, node):
        self.checks.append(f"SIZE({spelled}, {node[1]})")
        if node[0] == "struct":
            fields = set(re.findall(r"^    \S.*?(\w+) : \d+;", ty.body(node), re.M))      # a bit-field has no address
            for n, t, off, bits in node[2]:
                full = self.layout(ty, t)[0] * 8
                if IDENT.match(n) and n not in fields and off % 8 == 0 and bits == full:
                    self.checks.append(f"OFFS({spelled}, {n}, {off // 8})")


def write(path, text):
    path = os.path.join(ROOT, path)
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write(text)


def hidden(units):
    """{global's name: files with a static of that name at file scope}, for the globals no shared header can declare:
    the declaration would clash with the static in the other file."""
    static, public = {}, {}
    for src, _folder, _adr, _ty, _order, funcs, glob in units:
        for n, inside in [(f.name, "file" if f.static else "") for f in funcs] + [(g[0], g[2]) for g in glob]:
            if inside != "function":
                (static if inside else public).setdefault(n, set()).add(src)
    return {n: sorted(static[n] - public[n]) for n in public if static.get(n, set()) - public[n]}


def users(elf, rows, variables, start, size):
    """The files whose code or data refers to an address range."""
    gp, found, inside = elf.gp(), set(), lambda a: start <= a < start + max(size, 1)
    low = lambda w: (w & 0xFFFF) - ((w & 0x8000) << 1)
    for addr, length, src, *_rest in rows:
        high = {}
        for (w,) in struct.iter_unpack("<I", elf.read(int(addr, 16), length)):
            op, rs, rt = w >> 26, w >> 21 & 31, w >> 16 & 31
            if op == 3 and inside((w & 0x3FFFFFF) << 2) or op >= 8 and rs == 28 and inside(gp + low(w)) or op >= 8 and rs in high and inside(high[rs] + low(w)):
                found.add(src)
            if op == 15:
                high[rt] = (w & 0xFFFF) << 16
    for (addr, *_name), row in variables.items():
        data = elf.read(addr, row[1] & ~3) or b""
        if any(inside(w) for (w,) in struct.iter_unpack("<I", data)):
            found.add(row[2])
    return found


def header_functions(units, lines, size):
    """The inline functions that headers define: [header, first line, name, prototype, copies, size, address of the first copy], in the order of the headers"""
    seen = {}
    for _src, _folder, _adr, ty, _order, funcs, _glob in units:
        for f in funcs:
            if f.header:
                pars = ", ".join(ty.decl(t, n) for n, t, _o in f.params) or "void"
                at = lines.get(f.addr, ([(0, 0)],))[0]
                seen.setdefault((f.header, at[0][1], f.name), []).append((f.addr, f"{ty.decl(f.ret, f.name)}({pars})"))
    return [[*key, copies[0][1], len(copies), size.get(copies[0][0], 0), f"0x{copies[0][0]:08X}"] for key, copies in sorted(seen.items())]


def variadic(elf, f, size):
    """Is it declared with "..."?  The debug info doesn't say, but the function starts by saving every argument register
    after its last parameter: sd $a2,N($fp); sd $a3,N+8($fp) ... sd $t3, or with $sp where the code is optimised. Not further than its own size: InitKanjiFont has 40 bytes,
    and the function behind it does have one"""
    code = elf.read(f.addr, min(120, size)) or b""
    saved = {w >> 16 & 31 for w, in struct.iter_unpack("<I", code) if w >> 26 == 63 and w >> 21 & 31 in (29, 30)}
    return bool(f.params) and saved >= set(range(4 + len(f.params), 12)) and len(f.params) < 8


def asm_only(w):
    """An instruction that C can't give? tools/rules.c has the same (is_asm_only)"""
    op, rs, rt, fn = w >> 26, w >> 21 & 31, w >> 16 & 31, w & 63
    return (op in (16, 18, 47, 51, 54, 62) or op == 17 and (rs in (2, 6) or rs == 16 and fn in (40, 41)) or op == 0 and (fn in (15, 40, 41, 12) or w in (0x1000D, 0x4D)) or
            op == 1 and rt >= 24 or op == 28 and (fn in (4, 8, 9, 40, 41) or fn >= 48))


def release_tables(elf):
    """config/header_lines.csv, the lines of inline functions that gave code: [header, line, instructions, how many of them C can't give]. For an inline
    function of a .c file `header` is that file. The records don't mark one: show.inlined_lines() has the proof. A line of a function itself is never in the table.
    config/prototype_locals.csv: [function, local] of the prototype's debug info, which lists every local"""
    import show
    count = {}
    with open(os.path.join(ROOT, "config", "functions.csv"), encoding="utf-8", newline="") as f:
        unit = {int(row["address"], 16): row["file"] for row in csv.DictReader(f)}
    everything = show.debug_records(elf)
    inlined = show.inlined_lines(unit, everything)
    for start, records in everything.items():
        lines = [(a, what) for a, _j, kind, what in records if kind == "line"]
        ends = [a for a, _what in lines[1:]] + [max([a for a, _j, kind, _w in records if kind == "}"] + [lines[-1][0] if lines else 0])]
        for (a, (line, header)), end in zip(lines, ends):
            if not header and line in inlined.get(start, ()):
                header = unit[start]
            if header and a < end:
                words = struct.unpack(f"<{(end - a) // 4}I", elf.read(a, end - a))
                n = count.setdefault((header, line), [0, 0])
                n[0], n[1] = n[0] + len(words), n[1] + sum(map(asm_only, words))
    table = [("config/header_lines.csv", ["header", "line", "instructions", "not_from_c"], [[h, l, *n] for (h, l), n in sorted(count.items())])]
    older = os.path.join(ROOT, "orig", _game.get("prototype", "?"))
    if os.path.exists(older):
        found = {(f.name, n) for u in stabs.units(stabs.Elf(older)) if stabs.is_own(u[1], u[0]) for f in u[5] for n, _t, _o in f.locals}
        table.append(("config/prototype_locals.csv", ["function", "local"], sorted(found)))
    for name, head, data in table:
        with open(os.path.join(ROOT, name), "w", encoding="utf-8", newline="") as f:
            w = csv.writer(f, lineterminator="\n")
            w.writerow(head)
            w.writerows(data)


def main():
    elf = stabs.Elf(os.path.join(ROOT, "orig", EXE))
    h, rows, protos, globs, variables, missing = Header(), [], [], {}, {}, []
    symbols, rodata = elf.symbols((0, 1, 2)), elf.sections[".rodata"]
    data = elf.sections[".data"]
    size = {}
    for a, s, n, fn in symbols:
        if fn:
            size[a] = max(size.get(a, 0), s)
    where = elf.globals()
    size_of = {(a, n.partition(".")[0]): s for a, s, n, fn in symbols if not fn}     # by name too: an empty array shares its address
    units = [u for u in stabs.units(elf) if stabs.is_own(u[1], u[0])]
    clash = hidden(units)
    differs = lambda src, text: next((n for n in h.own.get(src, {}) if re.search(rf"\b{n}\b", text)), None)
    leave_out = lambda n, what: f"// {n}: {what} here and static in {', '.join(clash[n])}, so each file declares its own"
    for src, _folder, _adr, ty, *_rest in units:
        h.add(src, ty)
    h.choose()
    for src, _folder, _adr, ty, _order, funcs, glob in units:
        unit = []
        for f in funcs:
            pars = ", ".join(ty.decl(t, n) for n, t, _o in f.params) or ("" if f.name in NO_PROTOTYPE else "void")
            pars += ", ..." if variadic(elf, f, size.get(f.addr) or 120) else ""
            proto = f"{ty.decl(f.ret, f.name)}({pars})"
            rows.append([f"0x{f.addr:08X}", size.get(f.addr, 0), src, "static" if f.static else "", f.name, proto, f.header])
            if not f.static:
                proto = f"{ty.decl(f.ret, f.name)}()" if f.name in NO_PROTOTYPE else proto
                own = differs(src, proto)
                unit.append(leave_out(f.name, "global") if f.name in clash else f"// {f.name}: takes this file's own {own}, so it is declared there" if own else proto + ";")
        if unit:
            protos.append(f"// {src}\n" + "\n".join(unit) + "\n")
        for n, node, static, v in glob:
            addr = v if static else where.get(n)
            text, small = ty.decl(node, n), False
            if node[0] == "ref" and ty.t.get(node[1], ("",))[0] == "array" and f"{n}[0]" in text:      # declared as name[]
                one = h.layout(ty, ty.t[node[1]][2])[0]
                text, unsized = text.replace(f"{n}[0]", f"{n}[{size_of.get((addr, n), 0) // one or ''}]", 1), text.replace(f"{n}[0]", f"{n}[]", 1)
                # x[] = { ... } of up to 8 bytes went to .data, because it had no size yet. The code reaches it with lui, not through $gp, and a header
                # with the size would change that
                small = addr and size_of.get((addr, n), 0) <= 8 and data[3] <= addr < data[3] + data[5]
            if not addr:
                missing.append(f"{src}: {text}")
                continue
            if not static and (rodata[3] <= addr < rodata[3] + rodata[5] or n in CONST_SMALL):       # the debug info doesn't record const; the section shows it
                text, unsized = "const " + text, "const " + unsized if small else None
            row = [f"0x{addr:08X}", size_of.get((addr, n), 0) or h.layout(ty, node)[0], src, "static" if static else "", n, text]
            if variables.setdefault((addr, n, src), row) != row:
                raise SystemExit(f"two variables at one address: {variables[addr, n, src]} and {row}")
            if not static and n not in globs:
                globs[n] = (src, unsized if small else text, where.get(n))
    for key in sorted(h.defs, key=lambda k: (k[0] != "typedef", k[1])):
        ty, ref = h.defs[key]
        if key[0] == "tag" and ty.t[ref[1]][0] == "enum":
            h.emit(key)
    for key in list(h.defs):
        h.emit(key)
    h.emit_own()
    guard = lambda name, body: f"{NOTE}#ifndef {name}\n#define {name}\n\n{body}\n#endif\n"
    write("include/types.h", guard("HH_TYPES_H", "\n".join(h.out) + "\n"))
    write("include/functions.h", guard("HH_FUNCTIONS_H", '#include "types.h"\n#include "library.h"\n\n' + "\n".join(protos)))
    several = {n: [r[2] for (_a, m, _s), r in variables.items() if m == n and not r[3]] for n in globs}        # a header defined it: -fcommon allows that
    declared = lambda n, text: text[:text.rindex("[")] + "[]" if n in UNSIZED else text
    by_file = {}
    for n, (src, text, addr) in globs.items():
        if len(several[n]) > 2:
            by_file.setdefault(f"defined in a header of the original, without `extern`: every file that included it has a record of the variable", []).append(
                f"{text};    // 0x{addr:08X}, {len(several[n])} files")
            continue
        by_file.setdefault(src, []).append(leave_out(n, "global") if n in clash else f"// {n}: has this file's own {differs(src, text)}, so it is declared there" if differs(src, text) else f"// {n}: its type has no name, so only its own file can declare it" if text.startswith(("struct {", "union {", "enum {")) else f"extern {declared(n, text)};" + (f"    // 0x{addr:08X}" if addr else ""))
    for n, why in VOLATILE_GLOBALS.items():
        lines = by_file[globs[n][0]]
        at = next(i for i, line in enumerate(lines) if line.startswith(f"extern {declared(n, globs[n][1])};"))
        lines[at] = f"extern volatile {lines[at][7:]}, volatile: {why}"
    for n, (macro, why) in CONST_ELSEWHERE.items():
        lines = by_file[globs[n][0]]
        at = next(i for i, line in enumerate(lines) if line.startswith(f"extern {declared(n, globs[n][1])};"))
        lines[at] = f"#ifdef {macro}\n{lines[at]}\n#else\nextern const {lines[at][7:]}, {why}\n#endif"
    write("include/globals.h", guard("HH_GLOBALS_H", '#include "types.h"\n\n' + "\n".join(f"// {s}\n" + "\n".join(v) + "\n" for s, v in by_file.items())))
    for name, head, data in (("config/functions.csv", ["address", "size", "file", "static", "name", "prototype", "header"], sorted(rows)),
                             ("config/headers.csv", ["header", "line", "name", "prototype", "copies", "size", "address"], header_functions(units, stabs.source_lines(elf), size)),
                             ("config/variables.csv", ["address", "size", "file", "static", "name", "declaration"], [variables[k] for k in sorted(variables)]),
                             ("config/symbols.csv", ["address", "size", "name"], [[f"0x{a:08X}", s, n] for a, s, n, _f in symbols])):
        with open(os.path.join(ROOT, name), "w", encoding="utf-8", newline="") as f:
            w = csv.writer(f, lineterminator="\n")
            w.writerow(head)
            w.writerows(data)
    release_tables(elf)
    for a, s, n, fn in symbols:
        if n in CONTENTS and not fn:
            numbers = ", ".join(str(x) for x in elf.read(a, s))
            write(CONTENTS[n], f"// {os.path.basename(CONTENTS[n])} -- generated by tools/extract.py: what {n} holds in the executable\n" + "\n".join(textwrap.wrap(numbers, 116)) + "\n")
    write("build/check_types.c", '#include "types.h"\n#define CAT2(a, b) a##b\n#define CAT(a, b) CAT2(a, b)\n'
          "#define SIZE(t, n) typedef char CAT(size_, __LINE__)[sizeof(t) == (n) ? 1 : -1];\n"
          "#define OFFS(t, m, n) typedef char CAT(offs_, __LINE__)[(unsigned int) &((t *) 0)->m == (n) ? 1 : -1];\n" + "\n".join(h.own_out + h.checks) + "\n")
    nameless = [n for n, (_s, text, _a) in globs.items() if text.startswith(("struct {", "union {", "enum {"))]
    for n in sorted(set(clash) | set(nameless)):
        for addr, length, src in [(int(r[0], 16), r[1], r[2]) for r in rows if r[4] == n and not r[3]] + [(a, r[1], r[2]) for (a, m, _s), r in variables.items() if m == n and not r[3]]:
            others = users(elf, rows, variables, addr, length) - {src}
            print(f"left out of the headers: {n} of {src}" + (f"   WARNING: used in {', '.join(sorted(others))}" if others else ""))
    for m in missing:
        print("no address, so not listed:", m)
    print(f"{len(h.out)} types ({len(h.checks)} layout checks), {len(rows)} functions, {len(globs)} globals")


if __name__ == "__main__":
    main()
