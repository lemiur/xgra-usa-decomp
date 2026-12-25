"""Compare every compiled function with the retail executable.

  compare.py              build what changed, compare everything, print the score
  compare.py --diff NAME  show one function side by side with the original
  compare.py --todo [N]   the N smallest functions not written yet (default 20)

A function matches when it has the original's length, every instruction is identical, and every address the
linker would fill in points at the same function, variable or constant as in the original. For a constant that
means the same contents: every byte of a string, float or table, and for a switch the same arm for every case.
The static variables declared inside a function are part of it, used or not: the same ones, with the original's size and
contents. DECLARE lines are about the other variables a file defines: size, initial contents, and whether they are
static. They need fixing, but they don't change a function's verdict or the exit code.

CONSTANTS lines are about a file's constants as a whole, its .rodata: every byte of it, in its order, and with nothing
missing between two files. They count for the exit code. Code that can't be reached leaves no instructions, so its texts
have no reader; only this shows whether they are there. A file is checked when all its functions are written, and what stands
between the files when all files are complete, but for places where the linker put a library between them.

config/original_asm.csv lists functions that were assembly in the original. They get an ASM line and count neither as matched nor as different, but
they must be identical all the same.

config/lost_texts.csv lists texts whose code is lost, so src/ can't have them: [file, address, text]. In a header they are those of inline functions
that nothing in the game calls, and the address is empty. A file that includes such a header must have its whole run of texts in the original, once,
in the list's order, and every other byte must be right; else it is a CONSTANTS line. In a .c file they are texts of that file itself that no code
reads. There each text has its address in the original, and it must stand exactly there, once, with every other byte of the file right. The last line of
the output says how many files count that way."""
import csv
import hashlib
import json
import os
import re
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import build
import stabs

ROOT = build.ROOT
R_32, R_26, R_HI16, R_LO16, R_GPREL16, R_LITERAL = 2, 4, 5, 6, 7, 8
sext = lambda x: (x & 0xFFFF) - ((x & 0x8000) << 1)


def table(name):
    with open(os.path.join(ROOT, "config", name), encoding="utf-8", newline="") as f:
        return list(csv.DictReader(f))


def retail_path():
    """The executable that config/game.json names: in orig/ here, or in the checkout this git worktree belongs to"""
    with open(os.path.join(ROOT, "config", "game.json"), encoding="utf-8") as f:
        exe = json.load(f)["exe"]
    here = os.path.join(ROOT, "orig", exe)
    link = os.path.join(build.TOP, ".git")
    if not os.path.exists(here) and os.path.isfile(link):
        with open(link, encoding="utf-8") as f:
            main = f.read().split(":", 1)[1].strip().split("/.git/")[0]
        return os.path.join(main if os.name == "nt" else build.linux_path(main), os.path.relpath(ROOT, build.TOP), "orig", exe)
    return here


def is_branch(w):
    """A MIPS branch, with its distance in the low half"""
    op = w >> 26
    return 4 <= op <= 7 or 20 <= op <= 23 or op == 1 or op == 17 and w >> 21 & 31 == 8


class Retail:
    def __init__(self):
        self.assembly = {row["name"] for row in table("original_asm.csv")} if os.path.exists(os.path.join(ROOT, "config", "original_asm.csv")) else set()
        self.lost_texts = table("lost_texts.csv") if os.path.exists(os.path.join(ROOT, "config", "lost_texts.csv")) else []
        self.elf = stabs.Elf(retail_path())
        self.funcs = table("functions.csv")
        self.by_unit = {(f["file"], f["name"]): f for f in self.funcs}
        self.home = {(v["file"], v["name"]) for v in table("variables.csv") + self.funcs}
        self.addr, self.at, self.local, self.size, self.globals = {}, {}, {}, {}, {}
        files = [v["name"] for v in table("variables.csv") if not v["static"]]
        self.in_header = {n for n in files if files.count(n) > 2}        # a header defines it without `extern`, so every file does (globals.h)
        self.kind = {int(v["address"], 16): kind_of(v["declaration"]) for v in table("variables.csv")}
        for s in table("symbols.csv"):
            a = int(s["address"], 16)
            self.addr.setdefault(s["name"], a)
            if s["name"] not in ("gcc2_compiled.", "__gnu_compiled_c"):
                self.at.setdefault(a, s["name"])
        for v in table("variables.csv") + self.funcs:
            if v["static"]:
                self.local.setdefault((v["file"], v["name"]), []).append(int(v["address"], 16))
        r = self.elf.sections[".symtab"]
        strs = self.elf.list[r[6]][1][4]
        for n, value, size, info, _o, sec in struct.iter_unpack("<IIIBBH", self.elf.section(".symtab")):
            if n and sec:
                if info >> 4:
                    self.globals[self.elf.cstr(strs + n)] = value
                if info & 15 in (1, 2):
                    self.size[value] = max(size, self.size.get(value, 0))
        for v in table("variables.csv"):                      # the symbol table has no size for some statics
            self.size[int(v["address"], 16)] = self.size.get(int(v["address"], 16), 0) or int(v["size"])
        self.addr.update(self.globals)
        self.global_at = set(self.globals.values())
        self.gp = self.elf.gp()
        self.inner = self.local_statics()
        self.inner_at = {(k.split("|")[0], k.split("|")[2], a) for k, v in self.inner.items() for a in v}
        self.empty = {(v["file"], v["name"]) for v in table("variables.csv") if v["size"] == "0"}        # int x[] = { };
        self.inner_of = {}
        for k in self.inner:
            file, func, name = k.split("|")
            self.inner_of.setdefault((file, func), []).append(name)

    def local_statics(self):
        """{"file|function|name": [addresses]} of the static variables declared inside functions, in source order.
        Kept in build/, because reading all the debug records takes a while."""
        st = os.stat(retail_path())
        code = b"".join(build.read(os.path.abspath(p)) for p in (__file__, stabs.__file__))
        key = hashlib.sha256(f"{st.st_size} {st.st_mtime_ns}".encode() + code).hexdigest()
        cache = os.path.join(build.BUILD, "statics.json")
        try:
            with open(cache, encoding="utf-8") as f:
                old = json.load(f)
            if old["key"] == key:
                return old["statics"]
        except (OSError, ValueError, KeyError):
            pass
        out = {}
        files = {f["file"] for f in self.funcs}
        for fname, _adr, recs in stabs.mdebug_files(self.elf):
            if fname not in files:
                continue
            func = ""
            for code, value, s in recs:
                m = re.match(r"([^:]+):([FfV])", s) if code in (stabs.N_FUN, stabs.N_STSYM, stabs.N_LCSYM) else None
                if m and m[2] == "V":
                    out.setdefault(f"{fname}|{func}|{m[1]}", []).append(value)
                elif m and code == stabs.N_FUN:
                    func = m[1]
        build.save(cache, json.dumps({"key": key, "statics": out}).encode())
        return out

    def name(self, a):
        return self.at.get(a, f"0x{a:X}")

    def library_between(self, unit, after):
        """Did the linker put a library between these two files? Then functions that aren't the studio's stand between theirs"""
        ends = [int(f["address"], 16) + int(f["size"]) for f in self.funcs if f["file"] == unit]
        starts = [int(f["address"], 16) for f in self.funcs if f["file"] == after]
        own = {int(f["address"], 16) for f in self.funcs}
        return bool(ends and starts) and any(max(ends) <= a < min(starts) and a not in own for a, _s, _n, _f in self.elf.symbols((2,)))

    def bytes(self, a, n):
        """n bytes of the running game's memory at the start: zeros where the file has none"""
        d = self.elf.read(a, n)
        if d is None and any(r[1] == 8 and r[2] & 2 and r[3] <= a and a + n <= r[3] + r[5] for _n, r in self.elf.list):
            return bytes(n)
        return d


class ObjFile:
    """The parts of a compiled object that matter here."""

    def __init__(self, d):
        off, = struct.unpack_from("<I", d, 32)
        ent, num, strx = struct.unpack_from("<HHH", d, 46)
        raw = [struct.unpack_from("<10I", d, off + i * ent) for i in range(num)]
        text = lambda p: d[p:d.index(b"\0", p)].decode("euc_jp", "replace")
        self.names = [text(raw[strx][4] + r[0]) for r in raw]
        self.data = [b"" if r[1] == 8 else d[r[4]:r[4] + r[5]] for r in raw]
        self.align = [max(r[8], 1) for r in raw]
        self.number = {n: i for i, n in reversed(list(enumerate(self.names)))}
        self.syms, self.rel = [], {}
        for i, r in enumerate(raw):
            if r[1] == 2:
                for n, value, size, info, _o, sec in struct.iter_unpack("<IIIBBH", self.data[i]):
                    self.syms.append((text(raw[r[6]][4] + n) if n else "", value, size, info & 15, info >> 4, sec))
        for i, r in enumerate(raw):
            if r[1] == 9:                                     # {offset: (type, symbol)} of the section it applies to
                self.rel[self.names[r[7]]] = {o: (info & 0xFF, self.syms[info >> 8]) for o, info in struct.iter_unpack("<II", self.data[i])}

    def section(self, name):
        return self.data[self.number[name]] if name in self.number else b""


class Obj:
    """One compiled unit. `real` is the object itself. `named` is the same code assembled with every constant and
    static visible by name, so that its relocations say what the source refers to and not just "section + offset".
    Only names are taken from it. Offsets come from `real`: when a static is reached through $gp with an offset that
    isn't 0, the assembler writes that offset less the static's address into `named`."""

    def __init__(self, unit, retail):
        self.unit, self.r = unit, retail
        d = build.read(build.obj_path(unit))
        at = d.rindex(build.MARK)
        extra = json.loads(d[at + len(build.MARK):])
        self.real, self.named = ObjFile(d[:extra["object"]]), ObjFile(d[extra["object"]:at])
        self.sizes, self.strings, self.owner = extra["sizes"], set(extra["strings"]), extra["owner"]
        self.name_what_sn_does_not()
        self.code = self.real.section(".text")
        self.rel = self.named.rel.get(".text", {})
        self.where = {s[0]: s for s in self.named.syms if s[0] and s[5]}
        text = self.real.number.get(".text", -1)              # SN's assembler leaves an empty section out: a file with nothing but data
        self.local = {s[0] for s in self.real.syms if s[0] and s[3] in (0, 1, 2) and not s[4]}         # what is static here
        self.funcs = [(n, v, s) for n, v, s, typ, _b, sec in self.real.syms if typ == 2 and sec == text]
        self.trouble = self.check_twins()
        self.place = {}                                       # {where .rodata starts in the original, by a reference: the lowest offset that says so}

    def name_what_sn_does_not(self):
        """SN's assembler reaches a variable of .sdata as "section + offset" even in `named`, and a switch table names the labels in it, where Sony's
        says ".text + offset". Give the first its name back, and the second its offset"""
        text = next((s for s in self.named.syms if s[3] == 3 and s[5] == self.named.number.get(".text")), None)
        gp0 = struct.unpack_from("<i", self.real.section(".reginfo"), 20)[0]
        for sec, rel in self.named.rel.items():
            for off, (typ, sym) in list(rel.items()):
                if typ == R_GPREL16 and sym[3] == 3:
                    at = sext(int.from_bytes(self.real.section(sec)[off:off + 4], "little")) + gp0
                    inside = [s for s in self.named.syms if s[0] and s[3] != 3 and s[5] == sym[5] and s[1] <= at]
                    if inside:
                        rel[off] = typ, max(inside, key=lambda s: s[1])
                elif typ == R_32 and re.match(r"\$L\d", sym[0]) and text and sym[5] == text[5]:
                    rel[off] = typ, text
                    n = self.named.number[sec]
                    self.named.data[n] = self.named.data[n][:off] + self.real.section(sec)[off:off + 4] + self.named.data[n][off + 4:]

    def check_twins(self):
        """The two assemblies must be the same code, or the names can't be trusted."""
        lost = [s[0] for s in self.real.syms if re.search(r"^[A-Za-z_]\w*\.\d+$", s[0]) and s[0] not in self.owner]
        if lost:
            return f"can't tell which function {lost[0]} belongs to"
        a, b = self.code, self.named.section(".text")
        ra, rb = self.real.rel.get(".text", {}), self.rel
        for n in (".data", ".sdata", ".rodata", ".lit4", ".lit8", ".sbss", ".bss"):
            if len(self.real.section(n)) != len(self.named.section(n)):
                return f"the named assembly has another {n} than the real one"
        if len(a) != len(b) or {o: t for o, (t, _s) in ra.items()} != {o: t for o, (t, _s) in rb.items()}:
            return "the named assembly differs from the real one"
        for i in range(0, len(a), 4):
            if a[i:i + 4] != b[i:i + 4]:
                mask = 0xFC000000 if ra.get(i, (0,))[0] == R_26 else 0xFFFF0000
                if i not in ra or (int.from_bytes(a[i:i + 4], "little") ^ int.from_bytes(b[i:i + 4], "little")) & mask:
                    return "the named assembly differs from the real one"
        return None

    def functions(self):
        return self.funcs

    def left_out(self):
        """The game's functions that the source defines and the object doesn't have: the compiler drops a static one that nothing calls"""
        with open(os.path.join(build.SRC, self.unit), encoding="utf-8") as f:
            defined = re.findall(r"^(?!extern|typedef|#|//)[\w][\w *]*?\b(\w+)\([^;{}]*\)\n\{", f.read(), re.M)
        have = {f[0] for f in self.funcs}
        return [n for n in defined if n not in have and (self.unit, n) in self.r.by_unit]

    def offset(self, secname, off, sym, value):
        """The real object has `value` in the address field at secname+off: how far is that from `sym`, a symbol of
        `named`?  None when the two objects don't say the same thing."""
        name, start, _size, typ, _bind, sec = self.real.rel.get(secname, {}).get(off, (0, ("", 0, 0, -1, 0, 0)))[1]
        if typ != 3:
            return value if name == sym[0] else None          # the symbol itself
        if not 0 < sym[5] < 0xFF00 or self.named.names[sym[5]] != self.real.names[sec]:
            return None
        return start + value - sym[1]                         # both count from the start of the section

    # ------------------------------------------------------------ what an address means

    def retail_address(self, name, func):
        """Where the original has the variable or function this unit calls `name`, or None"""
        base, _, number = name.partition(".")
        if number.isdigit():                                  # GCC's name for a static inside a function
            owner = self.owner.get(name, func)                # a function can have several of one name, in blocks of its own: count them
            mine = sorted(int(n.partition(".")[2]) for n, f in self.owner.items() if f == owner and n.partition(".")[0] == base)
            theirs = self.r.inner.get(f"{self.unit}|{owner}|{base}") or []
            k = mine.index(int(number)) if int(number) in mine else 0
            return theirs[k] if k < len(theirs) else None
        inside = [a for a in self.r.local.get((self.unit, name), []) if (self.unit, name, a) not in self.r.inner_at]
        known = self.r.globals.get(name)
        if name in self.local:                                # static here: not the same thing as a global of another file
            return inside[0] if inside else known if (self.unit, name) in self.r.home else None
        if known is not None:                                 # global here: never this file's static of the same name
            return known
        if inside and (name in self.where or (self.unit, name) in self.r.by_unit):       # or a static function not written yet
            return inside[0]
        return None

    def points_at(self, sym, addend, have, func):
        """Is `have`, an address in the retail game, what our symbol + addend stands for?  -> (bool, description)"""
        name, value, _size, typ, _bind, sec = sym
        secname = self.named.names[sec] if 0 < sec < 0xFF00 else ""
        if typ == 3 and secname in (".lit4", ".lit8", ".rodata"):        # a float or double the assembler set aside
            n = 4 if secname == ".lit4" else 8
            ours, theirs = self.named.section(secname)[value + addend:][:n], self.r.bytes(have, n)
            show = lambda b: f"{struct.unpack('<f' if n == 4 else '<d', b)[0]:.{9 if n == 4 else 17}g}" if b and len(b) == n else "nothing"
            if ours == theirs and secname == ".rodata":
                self.found(have, value + addend)
            return ours == theirs, show(ours) + ("" if ours == theirs else f", original has {show(theirs)}")
        if typ == 3 or name.startswith("$"):
            return self.same_constant(name, secname, addend, have, func)
        a = self.retail_address(name, func)
        text = name + (f"{addend:+#x}" if addend else "")
        if a is None:
            return False, text + " (the original has no such name here)"
        if a + addend == have and secname == ".rodata":
            self.found(a, value)
        return a + addend == have, text

    def same_constant(self, name, secname, addend, have, func):
        size = self.sizes.get(name)
        if not size or not 0 <= addend < size:
            return False, f"{name or secname}{addend:+#x} (outside any constant)"
        start = self.where[name][1]
        same, text = self.same_bytes(secname, start, size, have - addend, func, "text" if name in self.strings else "")
        if same and secname == ".rodata":
            self.found(have - addend, start)
        ours = self.named.section(secname)[start:start + size]
        if secname not in self.named.rel or not any(start <= o < start + size for o in self.named.rel[secname]):
            text = text or show_bytes(ours, "text" if name in self.strings else "")
        return same, text or "table"

    def same_bytes(self, secname, start, size, have, func, kind=""):
        """Compare `size` bytes of one of our sections with the retail game at `have`, following pointers.
        kind: how to show a difference; see show_bytes()"""
        ours, theirs = self.named.section(secname)[start:start + size].ljust(size, b"\0"), self.r.bytes(have, size)
        if theirs is None:
            return False, f"0x{have:X} is not in the game"
        rel = {o - start: r for o, r in self.named.rel.get(secname, {}).items() if start <= o < start + size}
        i = 0
        while i < size:
            if i not in rel:
                if ours[i] != theirs[i]:
                    if rel:
                        return False, f"byte {i} of the table differs"
                    if kind == "text":
                        return False, f"{show_bytes(ours, kind)}, original has {show_bytes(theirs, kind)}"
                    k = i // 4 * 4
                    return False, f"{show_bytes(ours[k:k + 4], kind)} at byte {k}, original has {show_bytes(theirs[k:k + 4], kind)}"
                i += 1
                continue
            typ, sym = rel[i]
            word = struct.unpack_from("<I", theirs, i)[0]
            addend = self.offset(secname, start + i, sym, struct.unpack_from("<i", self.real.section(secname), start + i)[0])
            if typ != R_32 or addend is None:
                return False, f"entry {i // 4} of the table can't be checked"
            if sym[3] == 3 and self.named.names[sym[5]] == ".text":          # a switch table: which arm, counted from the function's start
                f, mine = self.r.by_unit.get((self.unit, func)), next((s for n, s, _z in self.funcs if n == func), None)
                ok = f and mine is not None and word - int(f["address"], 16) == sym[1] + addend - mine
                text = f"entry {i // 4} goes to +{sym[1] + addend - (mine or 0):#x}, original to +{word - int(f['address'], 16) if f else 0:#x}"
            else:
                ok, text = self.points_at(sym, addend, word, func)
                text = f"entry {i // 4} is {text}" + ("" if ", original has " in text else f", original has {self.r.name(word)}")
            if not ok:
                return False, text
            i += 4
        return True, ""

    # ------------------------------------------------------------ constants as a whole

    def found(self, address, offset):
        """The original has the constant at `offset` of our .rodata at this address"""
        self.place[address - offset] = min(offset, self.place.get(address - offset, offset))

    def lost_runs(self):
        """[(file, its lost texts, where they start or None)] of the headers that this file includes, and of this file itself: there texts that stand one
        behind the other are one run. __FILE__ is the header's name as the #include spells it"""
        with open(os.path.join(build.SRC, self.unit), encoding="latin-1") as f:
            included = self.included = re.findall(r'^#include "([^"]+)"', f.read(), re.M)
        runs, own, end = {}, [], None
        for row in self.r.lost_texts:
            if row["file"] == self.unit:
                at, text = int(row["address"], 16), row["text"].replace("\\n", "\n").encode("latin-1")
                if at != end:
                    own.append((self.unit, [], at))
                own[-1][1].append((text, None))
                end = at + (len(text) + 8) // 8 * 8
                continue
            spelled = [i for i in included if os.path.basename(i).lower() == os.path.basename(row["file"]).lower()]
            if spelled:
                runs.setdefault(row["file"], []).append((None, spelled[0].encode("latin-1")) if row["text"] == "__FILE__" else
                                                          (row["text"].replace("\\n", "\n").encode("latin-1"), None))
        return [(name, texts, None) for name, texts in runs.items()] + own

    def is_complete(self):
        return {n for n, _v, _s in self.funcs} >= {name for unit, name in self.r.by_unit if unit == self.unit}

    def constants(self, differ):
        """What constants_from() says, for the place where the file's lost texts are taken into account. Those before the first reference move the start"""
        runs = self.lost_runs()
        base, text, end = self.constants_from(differ, None, runs)
        self.end = end
        if text and runs and base is not None:
            for shift in range(4, 1024, 4):
                b, wrong, end = self.constants_from(differ, base - shift, runs)
                if not wrong:
                    self.end = end
                    return b, ""
        return base, text

    def out_of_order(self, ours, header, at):
        """A file's texts stand in the order of its #includes. -> an included header whose texts are on the wrong side of `header`'s lost run at `at`"""
        names = [i.lower() for i in self.included]
        base = os.path.basename(header).lower()
        mine = next(k for k, n in enumerate(names) if os.path.basename(n) == base)
        for k, n in enumerate(self.included):
            there = re.search(rb"[/\0]" + re.escape(n.encode("latin-1")) + rb"\0", ours)
            if there and os.path.basename(n).lower() != base and (k < mine) != (there.start() < at):
                return n
        return None

    def lost_run_at(self, at, texts):
        """The size of this run of lost texts if the original has it at `at`, and the file name in it; else 0 and None"""
        start, path = at, None
        for text, spelled in texts:
            block = self.r.bytes(at, 256) or b""
            have = block.split(b"\0")[0]
            if text is not None and have != text or spelled is not None and not (have == spelled or have.endswith(b"/" + spelled)):
                return 0, None
            path = have if spelled is not None else path
            size = (len(have) + 8) // 8 * 8                   # each text starts at a multiple of 8
            if block[len(have):size].strip(b"\0"):
                return 0, None
            at += size
        return at - start, path

    def constants_from(self, differ, base, runs):
        """-> (where this unit's .rodata starts in the original, or None when that isn't known; the first thing that is wrong
        with it, or ""; where it ends there). Call it behind compare() and variables(): the references they followed say where it starts.
        differ: the functions that don't match. The arms of their switches may well stand elsewhere, so they are left out."""
        ours = self.real.section(".rodata")
        if not ours:
            return None, "", None
        if not self.place:
            return None, "nothing that matches refers to them, so their place in the original isn't known", None
        if base is None:
            base = min(self.place, key=self.place.get)        # where they disagree, something is missing or too much between them
        extra = 1024 + sum(len(text or b"") + 8 for _name, texts, _at in runs for text, _spelled in texts) if runs else 0
        theirs, rel, i, d = self.r.bytes(base, len(ours) + extra) or self.r.bytes(base, len(ours)), self.named.rel.get(".rodata", {}), 0, 0
        if theirs is None:
            return base, f"0x{base:X} is not in the game", base
        left, moved = list(runs), []                          # lost texts still to come; file names that the original has earlier, in a lost run
        while True:                                           # i counts in ours, i + d in the original
            if i % 8 == 0 and (i + d) % 8 == 0:
                run = next(((k, n, path) for k in left if k[2] in (None, base + i + d) for n, path in [self.lost_run_at(base + i + d, k[1])] if n), None)
                if run:
                    wrong = self.out_of_order(ours, run[0][0], i) if run[0][2] is None else None
                    if wrong:
                        return base, f"the lost texts of {os.path.basename(run[0][0])} are on the other side of those of {wrong} in the original: another order of the #includes", base + i + d
                    left.remove(run[0])
                    moved.append(run[2])
                    d += run[1]
                    continue
                here = ours[i:].split(b"\0")[0] if i < len(ours) and i not in rel else None
                if here and here in moved and theirs[i + d:i + d + len(here) + 1] != here + b"\0":
                    moved.remove(here)
                    n = (len(here) + 8) // 8 * 8
                    i, d = i + n, d - n
                    continue
            if i >= len(ours):
                break
            if d % 16 == 8 and i + 8 in rel and i % 16 == 8 and not any(ours[i:i + 8]) and any(theirs[i + d:i + d + 8]):      # a switch table starts at a multiple
                i, d = i + 8, d - 8                                                                          # of 16: the runs change what fills up
            elif d % 16 == 8 and i in rel and i % 16 == 0 and not any(theirs[i + d:i + d + 8]):
                d += 8
            if i + d + (4 if i in rel else 1) > len(theirs):
                return base, f"the original has nothing for +{i:#x}", base + i + d
            if i not in rel:
                if ours[i] != theirs[i + d]:
                    return base, self.other_constant(i, ours, theirs[d:] if d >= 0 else bytes(-d) + theirs), base + i + d
                i += 1
                continue
            sym, word = rel[i][1], struct.unpack_from("<I", theirs, i + d)[0]
            addend = self.offset(".rodata", i, sym, struct.unpack_from("<i", ours, i)[0])
            if addend is None:
                return base, f"the address at +{i:#x} can't be checked", base + i + d
            if sym[3] == 3 and self.named.names[sym[5]] == ".text":          # an entry of a switch table
                at = sym[1] + addend
                name, start = max(((n, s) for n, s, _z in self.funcs if s <= at), key=lambda f: f[1], default=("", 0))
                f = self.r.by_unit.get((self.unit, name))
                ok, text = name in differ or bool(f) and int(f["address"], 16) + at - start == word, f"{name}+{at - start:#x}"
            else:
                ok, text = self.points_at(sym, addend, word, None)
            if not ok:
                known = self.r.at.get(word) or (f"0x{word:X}" if self.r.elf.read(word, 4) else show_constant(theirs[i + d:]))
                return base, f"the address at +{i:#x} is {text}" + ("" if ", original has " in text else f", original has {known}"), base + i + d
            i += 4
        if left and left[0][2] is not None:
            return base, f"config/lost_texts.csv has {show_bytes(left[0][1][0][0], 'text')} at 0x{left[0][2]:X}, with {len(left[0][1]) - 1} behind it, and the original doesn't have them there", base + i + d
        if left:
            return base, f"it includes {os.path.basename(left[0][0])}, but the original doesn't have that header's lost texts here (config/lost_texts.csv)", base + i + d
        return base, "", base + i + d

    def other_constant(self, i, ours, theirs):
        """The constant with byte i, and what the original has in its place"""
        for name, start, _size, _typ, _bind, sec in self.where.values():
            size = self.sizes.get(name, 0)
            if sec < 0xFF00 and self.named.names[sec] == ".rodata" and start <= i < start + size:
                if name in self.strings and (start == 0 or not theirs[start - 1]):
                    return f"{show_bytes(ours[start:start + size], 'text')} at +{start:#x}, original has {show_constant(theirs[start:])}"
                break
        i -= i % 4
        return f"{show_bytes(ours[i:i + 4])} at +{i:#x}, original has {show_bytes(theirs[i:i + 4])}"

    # ------------------------------------------------------------ functions

    def compare(self, name, start, size):
        """-> (state, list of (retail word, our word, note)) ; state: 'match', 'differs' or 'no original'"""
        f = self.r.by_unit.get((self.unit, name))
        if not f:
            return "no original", []
        base, length = int(f["address"], 16), int(f["size"])
        want = struct.unpack(f"<{length // 4}I", self.r.elf.read(base, length))
        ours = struct.unpack(f"<{size // 4}I", self.code[start:start + size])
        gp0 = struct.unpack_from("<i", self.real.section(".reginfo"), 20)[0]         # what $gp offsets into this file's own data count from
        rel, high, waiting = {}, {}, []                       # index -> (type, symbol, index of the high half, of the low half)
        for off in sorted(o for o in self.rel if start <= o < start + size):
            typ, sym = self.rel[off]
            i = (off - start) // 4
            if typ == R_HI16:
                waiting.append((i, sym))      # optimised code mixes several addresses, and several high halves may share a low one
                high[sym] = i
            elif typ == R_LO16:
                mine = [h for h, s in waiting if s == sym]
                own = [h for h in mine if ours[h] >> 16 & 31 == ours[i] >> 21 & 31]   # two addresses in one symbol: the register tells
                for h in own or mine:
                    rel[h] = (typ, sym, h, i)
                waiting = [h for h in waiting if h[0] not in (own or mine)]
                rel[i] = (typ, sym, own[-1] if own else high.get(sym), i)
            else:
                rel[i] = (typ, sym, i, i)
        for h, sym in waiting:                                # one behind a jump back: its low half is where the jump goes
            back = range(h + sext(ours[h - 1]), h) if h and is_branch(ours[h - 1]) else ()
            low = next((i for i in back if i in rel and rel[i][0] == R_LO16 and rel[i][1] == sym and rel[i][3] == i), None)
            rel[h] = (R_LO16, sym, h, low) if low is not None else (R_HI16, sym, None, h)
            if low is not None and rel[low][2] is None and ours[h] >> 16 & 31 == ours[low] >> 21 & 31:
                rel[low] = (R_LO16, sym, h, low)              # the loop is entered at its end: no other high half comes before
        rows, good = [], len(want) == len(ours) and not self.trouble
        for i in range(max(len(want), len(ours))):
            w = want[i] if i < len(want) else None
            o = ours[i] if i < len(ours) else None
            note = ""
            if w is None or o is None:
                good = False
                note = "length"
            elif i in rel:
                typ, sym, h, l = rel[i]
                mask = 0xFC000000 if typ == R_26 else 0xFFFF0000
                have = addend = None
                if w & mask != o & mask:
                    good, note = False, "differs"
                else:
                    if typ == R_26:
                        have, addend = ((base + 4 * i) & 0xF0000000) | (w & 0x3FFFFFF) << 2, (o & 0x3FFFFFF) << 2
                    elif typ in (R_GPREL16, R_LITERAL):
                        real = self.real.rel[".text"][start + 4 * i][1]
                        local = real[3] == 3 or not real[4] and real[5]              # the section, or with SN's assembler a static of this file
                        have, addend = self.r.gp + sext(w), sext(o) + (gp0 if local else 0)
                    elif typ == R_LO16 and h is not None and l < len(want):
                        have, addend = ((want[h] & 0xFFFF) << 16) + sext(want[l]), ((ours[h] & 0xFFFF) << 16) + sext(ours[l])
                        addend = (addend + 0x80000000) % 0x100000000 - 0x80000000    # as an int; t[i - 7] is negative already
                    if addend is not None:
                        addend = self.offset(".text", start + 4 * i, sym, addend)
                    if have is None or addend is None:
                        same, note = False, "! an address that can't be checked"
                    else:
                        same, note = self.points_at(sym, addend, have, name)
                        if not same:
                            theirs = self.r.name(have) + (" of another file, or static in this one and not defined yet" if note == self.r.name(have) else "")
                            note = f"! points at {note}" + ("" if ", original" in note else f", original at {theirs}")
                    good = good and same
            elif w != o:
                good, note = False, "differs"
            rows.append((w, o, note))
        if self.trouble:
            rows.append((None, None, "! " + self.trouble))
        for label, owner in self.owner.items():
            wrong = self.wrong_static(label) if owner == name else ""
            if wrong:
                good = False
                rows.append((None, None, f"! static {label.partition('.')[0]}: {wrong}"))
        have = {label.partition(".")[0] for label, owner in self.owner.items() if owner == name}
        for base in self.r.inner_of.get((self.unit, name), []):
            if base not in have:
                good = False
                rows.append((None, None, f"! static {base}: missing; the original declares it in this function"))
        return ("match" if good else "differs"), rows

    # ------------------------------------------------------------ variables

    def wrong_static(self, name):
        """What is wrong with the size or contents of a variable that this unit defines, or \"\""""
        sym = next(s for s in self.real.syms if s[0] == name)
        a = self.retail_address(name, None)
        if a is None:
            return "the original has no such name here"
        mine, theirs = sym[2] or self.sizes.get(name, 0), self.r.size.get(a, 0)
        if (self.unit, name) in self.r.empty:                 # what stands at its address is the next variable
            return f"has {mine} bytes, and the original's is empty" if mine else ""
        if mine and theirs and mine != theirs:
            return f"has {mine} bytes, original has {theirs}"
        size = theirs or mine
        if sym[5] >= 0xFF00 or self.real.names[sym[5]] in (".bss", ".sbss"):
            return "has initial values in the original" if size and any(self.r.bytes(a, size) or b"\1") else ""
        same, text = self.same_bytes(self.named.names[self.where[name][5]], self.where[name][1], size, a, self.owner.get(name), self.r.kind.get(a, ""))
        return "" if same else "initial value: " + text

    def variables(self):
        """[(name, what is wrong)] for what this unit defines outside its functions"""
        out = []
        for name, value, _size, typ, bind, sec in self.real.syms:
            if not name or name[0] in "$." or typ == 3 or not sec or name in ("gcc2_compiled.", "__gnu_compiled_c") or name in self.owner:
                continue
            a = self.retail_address(name, None)
            if a is not None and sec < 0xFF00 and self.real.names[sec] == ".rodata":           # a const table. No function of its own file has to refer to it
                self.found(a, value)
            if a is not None and (self.r.globals.get(name) == a) != bool(bind):      # by name: the linker's _fbss has the address of a static
                out.append((name, "is static in the original" if bind else "is not static in the original"))
            if a is None or typ != 2 and sec != self.real.number.get(".text"):
                wrong = self.wrong_static(name)
                if wrong:
                    out.append((name, wrong))
                if a is not None and (self.unit, name) not in self.r.home and not (sec >= 0xFF00 and name in self.r.in_header):
                    out.append((name, "is defined in another file in the original"))
        return out


def show_bytes(b, kind=""):
    """A constant as a person would like to see it; kind: "text", "float", "int" or "" when the type isn't known"""
    if kind == "text":
        s = b.rstrip(b"\0").decode("cp932", "backslashreplace")
        return json.dumps(s, ensure_ascii=(sys.stdout.encoding or "").lower() not in ("utf-8", "cp932"))
    if kind in ("float", "int") and len(b) >= 4:
        v = struct.unpack_from(f"<{len(b) // 4}{kind[0]}", b)
        return ", ".join(f"{x:.9g}" if kind == "float" else str(x) for x in v[:8]) + (", ..." if len(v) > 8 else "")
    return "0x" + b[::-1].hex() if len(b) == 4 else b[:32].hex(" ", 4) + ("..." if len(b) > 32 else "")


def show_constant(b):
    """What stands at the start of b, when nothing says what it is: a text if it reads like one"""
    text = b.split(b"\0")[0]
    try:
        if len(text) > 1 and all(c.isprintable() or c in "\n\t\r" for c in text.decode("cp932")):
            return show_bytes(text, "text")
    except UnicodeDecodeError:
        pass
    return show_bytes(b[:4])


def kind_of(declaration):
    """How to show a variable's contents, from its declaration"""
    if "*" in declaration:
        return ""
    if re.search(r"\b(float|RwReal)\b", declaration):
        return "float"
    if re.search(r"\bchar\b.*\[", declaration):
        return "text"
    return "int" if re.search(r"\b(int|RwInt32|RwBool|BOOL|long)\b", declaration) else ""


def disassembler():
    try:
        import capstone
    except ImportError:
        return lambda w, a: ""
    md = capstone.Cs(capstone.CS_ARCH_MIPS, capstone.CS_MODE_MIPS64 | capstone.CS_MODE_LITTLE_ENDIAN)
    reg = "zero at v0 v1 a0 a1 a2 a3 t0 t1 t2 t3 t4 t5 t6 t7 s0 s1 s2 s3 s4 s5 s6 s7 t8 t9 k0 k1 gp sp fp ra".split()
    quad = {30: "lq", 31: "sq", 54: "lqc2", 62: "sqc2"}       # the EE's own, which capstone takes for something else
    second = {0: "madd", 1: "maddu", 16: "mfhi1", 17: "mthi1", 18: "mflo1", 19: "mtlo1", 24: "mult1", 25: "multu1", 26: "div1", 27: "divu1", 32: "madd1", 33: "maddu1"}
    floats = {24: "adda.s", 25: "suba.s", 26: "mula.s", 28: "madd.s", 29: "msub.s", 30: "madda.s", 31: "msuba.s", 22: "rsqrt.s", 40: "max.s", 41: "min.s"}

    def show(w, a):
        op, rt = w >> 26, w >> 16 & 31
        if op in quad:
            return f"{quad[op]} ${reg[rt] if op < 32 else f'vf{rt}'}, {hex(sext(w)) if sext(w) else ''}(${reg[w >> 21 & 31]})"
        rs, rd, sa, fn = w >> 21 & 31, w >> 11 & 31, w >> 6 & 31, w & 63
        if op == 0 and fn in (24, 25) and rd:                 # the EE's multiplication with three registers
            return f"{'mult' if fn == 24 else 'multu'} ${reg[rd]}, ${reg[rs]}, ${reg[rt]}"
        if op == 28 and fn in second:                         # the second multiplier and the sums of products
            m = second[fn]
            return f"{m} ${reg[rd]}" if m[:2] == "mf" else f"{m} ${reg[rs]}" if m[:2] == "mt" else f"{m} ${reg[rs]}, ${reg[rt]}" if m[:3] == "div" else f"{m} ${reg[rd]}, ${reg[rs]}, ${reg[rt]}"
        if op == 17 and rs == 16 and fn == 4:                 # the operand stands where others have the second one
            return f"sqrt.s $f{sa}, $f{rt}"
        if op == 17 and rs == 16 and fn in floats:
            m = floats[fn]
            return f"{m} $f{rd}, $f{rt}" if m[-3:] == "a.s" else f"{m} $f{sa}, $f{rd}, $f{rt}"
        return next((f"{m} {o}" for _a, _s, m, o in md.disasm_lite(struct.pack("<I", w), a)), "?")
    return show


def main():
    args = sys.argv[1:]
    if args[:1] != ["--todo"] and not build.sources():
        print(f"no .c files in {build.SRC}")
        return 2
    r = Retail()
    written = set()
    built = args[:1] == ["--todo"] or build.build()
    objs = [Obj(u, r) for u in build.sources() if os.path.exists(build.obj_path(u))]
    if args[:1] == ["--diff"]:
        dis = disassembler()
        for o in objs:
            for name, start, size in o.functions():
                if name == args[1]:
                    state, rows = o.compare(name, start, size)
                    print(f"{o.unit} {name}: {state}")
                    for i, (w, x, note) in enumerate(rows):
                        t = lambda v: f"{v:08x} {dis(v, 4 * i):30.30s}" if v is not None else " " * 39
                        print(f"{'*' if note in ('differs', 'length') or note.startswith('!') else ' '} {4 * i:4x}  {t(w)} | {t(x)} {note if note not in ('differs', 'length') else ''}")
                    return 0 if state == "match" else 1
        print("not compiled:" if built else "its file does not compile:", args[1])
        return 1
    bad = matched = size_ok = wrong_data = assembly = 0
    wrong_constants, without_texts = set(), set()
    blocks = []                                               # (start in the original, end, alignment, unit)
    for o in objs:
        differ = set()
        for name, start, size in o.functions():
            written.add((o.unit, name))
            if args[:1] == ["--todo"]:
                continue
            state, rows = o.compare(name, start, size)
            if state == "match" and name in r.assembly:
                assembly += 1
                state = "asm"
            elif state == "match":
                matched += 1
                size_ok += size
            else:
                bad += 1
                differ.add(name)
            wrong = sum(n in ("differs", "length") or n.startswith("!") for _w, _o, n in rows)
            print(f"  {'MATCH  ' if state == 'match' else 'ASM    ' if state == 'asm' else 'DIFFERS' if rows else 'UNKNOWN'} {o.unit:20s} {name}" + ("" if state == "match" else "  (identical; assembly in the original, counted apart)" if state == "asm" else f"  ({wrong} of {len(rows)} instructions)" if rows else "  (no such function in the original file)"))
        for name in o.left_out() if args[:1] != ["--todo"] else ():
            bad += 1
            print(f"  ABSENT  {o.unit:20s} {name}: it is in src/, but nothing in the file calls it, so the compiler left it out and nothing was compared")
        if args[:1] != ["--todo"]:
            for name, text in o.variables():
                wrong_data += 1
                print(f"  DECLARE {o.unit:20s} {name}: {text}")
            if o.is_complete():
                base, text = o.constants(differ)
                if base is not None and not text and o.lost_runs():
                    without_texts.add(o.unit)
                if text:
                    wrong_constants.add(o.unit)
                    print(f"  CONSTANTS {o.unit:18s} {text}")
                if base is not None:
                    blocks.append((base, o.end, o.real.align[o.real.number[".rodata"]], o.unit))
    if {f["file"] for f in r.funcs} <= {o.unit for o in objs if o.is_complete()}:        # each must start where the one before ends
        blocks.sort()
        for (_a, end, _n, unit), (start, _b, align, after) in zip(blocks, blocks[1:]):
            over = end - start
            left = r.bytes(end, -over).strip(b"\0") if over < 0 else b""          # what stands there; zeros fill up to the next file
            if over < 0 and r.library_between(unit, after):                       # a library's constants, then
                continue
            if left or over > 0 or (end + align - 1) // align * align != start:
                wrong_constants.add(unit)
                print(f"  CONSTANTS {unit:18s} " + (f"they run into those of {after}, by {over} bytes" if over > 0 else
                                                   f"{-over} bytes are missing at the end, before {after}" + (f"; the original has {show_constant(left)} there" if left else "")))
    if args[:1] == ["--todo"]:
        left = sorted((int(f["size"]), f["file"], f["prototype"]) for f in r.funcs if (f["file"], f["name"]) not in written and int(f["size"]))
        for s, u, p in left[:int(args[1]) if len(args) > 1 else 20]:
            print(f"{s:6d} bytes  {u:20s} {p}")
        return 0
    total = sum(int(f["size"]) for f in r.funcs)
    print(f"{matched} of {len(r.funcs)} functions match ({size_ok:,} of {total:,} bytes, {100 * size_ok / total:.2f}%)" + (f"; {bad} do not" if bad else "")
          + (f"; {assembly} are assembly in the original, counted apart" if assembly else "")
          + (f"; {wrong_data} wrong declaration{'s' * (wrong_data > 1)}" if wrong_data else "")
          + (f"; the constants of {len(wrong_constants)} file{'s' * (len(wrong_constants) > 1)} differ" if wrong_constants else "") + (f"; {len(without_texts)} files count without their lost texts" if without_texts else "") + ("" if built else "; some files do not compile"))
    return 1 if bad or wrong_constants or not built else 0


if __name__ == "__main__":
    sys.exit(main())
