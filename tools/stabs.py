"""Read the GCC debug records (stabs inside ECOFF .mdebug) that shipped in the game.

unit() yields, for every original source file: its types, its functions (return type, parameters,
locals, line count) and its globals, as C declarations."""
import bisect
import collections
import re
import struct


# What is particular to this game. tools/game.h has the same for the C tools: change both.
SPELLED = {n.lower(): n for n in ("XG4", "CODE", "Libraries", "main", "MATHS", "INPUT", "RES", "X", "ANIM", "UTILITY", "WorldRender", "XG4Col", "Collision", "MpegStr", "STREAM")}


def game_source(folder, src):
    """Where a source file of the debug records stands under src/, or None when it isn't part of this project (see tools/game.h)."""
    parts = []
    for p in (src if src[1:2] == ":" else folder + src).replace("\\", "/").split("/"):
        if p == ".." and parts:
            parts.pop()
        elif p not in ("", "."):
            parts.append(p)
    if len(parts) < 4 or parts[0] != "X:" or parts[1].lower() != "dev" or parts[3].lower() == "zlib" or src.endswith(".cpp"):
        return None
    if parts[-1][-2:] in (".c", ".C"):
        return "/".join(["Libraries" if parts[2] == "LIBRARIES" else parts[2]] + parts[3:])[:-1] + "c"
    return "/".join([SPELLED.get(p.lower(), p.lower()) for p in parts[2:-1]] + [parts[-1].lower()])


N_GSYM, N_FUN, N_STSYM, N_LCSYM, N_RSYM, N_SO, N_LSYM, N_PSYM, N_LBRAC, N_RBRAC = (
    0x20, 0x24, 0x26, 0x28, 0x40, 0x64, 0x80, 0xA0, 0xC0, 0xE0)
N_SOL = 0x84


# ---------------------------------------------------------------- ELF

class Elf:
    """Just enough of a 32-bit little-endian ELF: sections, symbols, bytes by address."""

    def __init__(self, path):
        with open(path, "rb") as f:
            self.data = d = f.read()
        if d[:4] != b"\x7fELF":
            raise SystemExit(f"{path} is not an ELF file")
        off, = struct.unpack_from("<I", d, 32)
        ent, num, strx = struct.unpack_from("<HHH", d, 46)
        raw = [struct.unpack_from("<10I", d, off + i * ent) for i in range(num)]
        names = raw[strx][4]
        self.list = [(self.cstr(names + r[0]), r) for r in raw]
        self.sections = dict(self.list)

    def cstr(self, p):
        return self.data[p:self.data.index(b"\0", p)].decode("euc_jp", "replace")

    def section(self, name):
        r = self.sections[name]
        return self.data[r[4]:r[4] + r[5]]

    def symbols(self, kinds=(1, 2)):
        """[(address, size, name, is_function)] from .symtab, by address"""
        r = self.sections[".symtab"]
        strs = self.list[r[6]][1][4]
        out = []
        for p in range(r[4], r[4] + r[5], 16):
            n, value, size, info, _o, shndx = struct.unpack_from("<IIIBBH", self.data, p)
            if info & 15 in kinds and shndx and n:
                out.append((value, size, self.cstr(strs + n), info & 15 == 2))
        return sorted(out)

    def globals(self):
        """{name: address} of the symbols every file can see. Two files' statics can share a name; these can't."""
        r = self.sections[".symtab"]
        strs = self.list[r[6]][1][4]
        return {self.cstr(strs + n): value for n, value, _size, info, _o, shndx in struct.iter_unpack("<IIIBBH", self.data[r[4]:r[4] + r[5]])
                if n and shndx and info >> 4}

    def gp(self):
        """The value of $gp: the linker's symbol, or what .reginfo says"""
        return self.globals().get("_gp") or struct.unpack_from("<I", self.section(".reginfo"), 20)[0]

    def read(self, addr, size):
        for _n, r in self.list:
            if r[2] & 2 and r[1] != 8 and r[3] <= addr and addr + size <= r[3] + r[5]:
                p = r[4] + addr - r[3]
                return self.data[p:p + size]
        return None


def mdebug_files(elf):
    """[(file name, start address, [(stab code or None, value, string)])]; the studio's own files have their name under src/"""
    sec = elf.sections[".mdebug"]
    d, base = elf.section(".mdebug"), sec[4]
    head = struct.unpack_from("<23I", d, 4)
    sym, strs, nfd, fds = head[8] - base, head[14] - base, head[17], head[18] - base
    for i in range(nfd):
        adr, rss, issb, _cb, isymb, csym = struct.unpack_from("<6I", d, fds + 72 * i)
        text = lambda o: d[strs + issb + o:d.index(b"\0", strs + issb + o)].decode("euc_jp", "replace")
        recs, joined = [], ""
        for j in range(csym):
            iss, value, bits = struct.unpack_from("<III", d, sym + 12 * (isymb + j))
            idx = bits >> 12
            code = idx & 0xFF if idx & 0xFFF00 == 0x8F300 else None
            s = text(iss) if iss != 0xFFFFFFFF else ""
            if code is not None and s.endswith("\\"):        # long records continue in the next one
                joined += s[:-1]
                continue
            recs.append((code, value, joined + s if code is not None else s))
            if code is not None:
                joined = ""
        so = [s for code, _value, s in recs if code == N_SO and s]
        folder = next((s for s in so if s.endswith("/")), "")
        src = next((s for s in so if not s.endswith("/")), text(rss))
        yield game_source(folder, src) or src, adr, recs


def source_lines(elf):
    """{function address: ([(address, source line)], [(first address, end address, depth)])} for every function: where
    statements start, and the lexical blocks that the compiler marked

    Several lines can start at one address: the last is the statement there, the others left no code. Only blocks without
    variables of their own are marked. Which nested block a variable belongs to isn't recorded."""
    sec = elf.sections[".mdebug"]
    d, base = elf.section(".mdebug"), sec[4]
    head = struct.unpack_from("<23I", d, 4)
    sym, strs, nfd, fds = head[8] - base, head[14] - base, head[17], head[18] - base
    out = {}
    for i in range(nfd):
        adr, _rss, issb, _cb, isymb, csym = struct.unpack_from("<6I", d, fds + 72 * i)
        cur, stack, blocks = None, [], []
        for j in range(csym):
            iss, value, bits = struct.unpack_from("<III", d, sym + 12 * (isymb + j))
            idx = bits >> 12
            code = idx & 0xFF if idx & 0xFFF00 == 0x8F300 else None
            at = strs + issb + iss
            s = d[at:at + 256] if iss != 0xFFFFFFFF else b""
            if s.startswith(b"$LM") and idx != 0xFFFFF:                   # SN's linker adds a second record without a line
                out.setdefault("lines", []).append((value, idx))
            elif code == N_FUN and re.match(rb"[^:\0]*:[Ff]", s):
                cur, stack, blocks = value, [], []
                out[cur] = ([], blocks)
            elif code == N_LBRAC and cur is not None:
                blocks.append([value + adr, 0, len(stack)])
                stack.append(blocks[-1])
            elif code == N_RBRAC and stack:
                stack.pop()[1] = value + adr
    lines = sorted(out.pop("lines", []), key=lambda t: t[0])
    starts = sorted(out)
    for addr, line in lines:
        k = bisect.bisect_right(starts, addr) - 1
        if k >= 0:
            out[starts[k]][0].append((addr, line))
    return out


# ---------------------------------------------------------------- types

PRIM = {"int", "char", "long int", "unsigned int", "long unsigned int", "long long int", "long long unsigned int",
        "short int", "short unsigned int", "signed char", "unsigned char", "float", "double", "long double",
        "complex int", "complex float", "complex double", "complex long double", "__builtin_va_list", "void"}
SHORT = {"long int": "long", "unsigned int": "unsigned int", "long unsigned int": "unsigned long",
         "long long int": "long long", "long long unsigned int": "unsigned long long", "short int": "short",
         "short unsigned int": "unsigned short"}


class Types:
    """The type table of one source file."""

    def __init__(self):
        self.t = {}            # number -> node
        self.name = {}         # number -> ("typedef" | "tag", name)

    def parse(self, s, i=0):
        c = s[i]
        if c.isdigit() or c == "(":
            m = re.compile(r"\((\d+),(\d+)\)|(\d+)").match(s, i)
            n, i = m.group(0), m.end()
            if i < len(s) and s[i] == "=":
                self.t[n], i = self.parse(s, i + 1)
                if self.t[n] == ("ref", n):                  # "20=20": void
                    self.t[n] = ("void",)
            return ("ref", n), i
        if c == "@":
            return self.parse(s, s.index(";", i) + 1)
        if c == "r":
            j = s.index(";", i)
            j = s.index(";", j + 1)
            j = s.index(";", j + 1)
            return ("range",), j + 1
        if c in "*&fkB":
            n, j = self.parse(s, i + 1)
            return ({"*": "ptr", "&": "ptr", "f": "func", "k": "const", "B": "volatile"}[c], n), j
        if c == "x":
            j = s.index(":", i)
            return ("xref", s[i + 1], s[i + 2:j]), j + 1
        if c == "a":
            _idx, j = self.parse(s, i + 2)
            lo, hi, j = self._bounds(s, j + 1)
            elt, j = self.parse(s, j)
            return ("array", hi - lo + 1, elt), j
        if c == "e":
            j, vals = i + 1, []
            while s[j] != ";":
                k = s.index(",", j)
                n, v = s[j:k].rsplit(":", 1)
                vals.append((n, int(v)))
                j = k + 1
            return ("enum", vals), j + 1
        if c in "su":
            m = re.compile(r"\d+").match(s, i + 1)
            size, j, fields = int(m.group(0)), m.end(), []
            while s[j] != ";":
                k = s.index(":", j)
                n = s[j:k]
                typ, k = self.parse(s, k + 1)
                m = re.compile(r",(\d+),(\d+);").match(s, k)
                fields.append((n, typ, int(m.group(1)), int(m.group(2))))
                j = m.end()
            return ("struct" if c == "s" else "union", size, fields), j + 1
        raise ValueError(f"stab type {s[i:i + 40]!r}")

    @staticmethod
    def _bounds(s, i):
        a = s.index(";", i)
        b = s.index(";", a + 1)
        num = lambda x: int(x, 8) if len(x) > 1 and x[0] == "0" else int(x)
        lo, hi = num(s[i:a]), num(s[a + 1:b])
        return lo, -1 if hi == 0xFFFFFFFF else hi, b + 1       # an upper bound of -1 is a [0] array

    def define(self, stab):
        """A 'name:t...' or 'name:T...' record."""
        n, rest = stab.split(":", 1)
        kinds = re.match(r"[tT]+", rest).group(0)
        node, _i = self.parse(rest, len(kinds))
        if n.strip():
            if "T" in kinds:
                self.name[node[1]] = ("tag", n)
            if "t" in kinds and node[1] not in self.name:
                self.name[node[1]] = ("typedef", n)
        return node[1], n, kinds

    # -- size in bits, to tell bit-fields from ordinary members
    def bits(self, node):
        k = node[0]
        if k == "ref":
            nm = self.name.get(node[1], (0, ""))[1]
            base = {"char": 8, "signed char": 8, "unsigned char": 8, "short int": 16, "short unsigned int": 16, "int": 32,
                    "unsigned int": 32, "float": 32, "long int": 64, "long unsigned int": 64, "long long int": 64,
                    "long long unsigned int": 64, "double": 64, "long double": 64}.get(nm)
            return base or (self.bits(self.t[node[1]]) if node[1] in self.t else None)
        return {"ptr": 32, "enum": 32}.get(k) or (node[1] * 8 if k in ("struct", "union") else self.bits(node[1]) if k in ("const", "volatile") else None)

    # -- C spelling
    def decl(self, node, name="", used=None, depth=0):
        k = node[0]
        put = lambda base: (base + " " + name).rstrip() if not name.startswith("[") else base + name
        if k == "ref":
            if node[1] in self.name:
                kind, n = self.name[node[1]]
                if n in ("__builtin_va_list", "__gnuc_va_list"):         # GCC's first name for plain void *
                    return "void *" + name
                if n in PRIM:
                    return put(SHORT.get(n, n))
                tgt = self.t.get(node[1], ("?",))
                if used is not None:
                    used.add((kind, n, True))
                return put(n if kind == "typedef" else f"{tgt[0] if tgt[0] in ('struct', 'union', 'enum') else 'struct'} {n}")
            return self.decl(self.t.get(node[1], ("void",)), name, used, depth)
        if k == "void":
            return put("void")
        if k == "range":
            return put("u_long128")
        if k in ("const", "volatile"):
            return self.decl(node[1], (k + " " + name).rstrip(), used, depth) if name.startswith("*") or self._is_ptr(node[1]) else k + " " + self.decl(node[1], name, used, depth)
        if k == "xref":
            word = {"s": "struct", "u": "union", "e": "enum"}[node[1]]
            return put(f"{word} {node[2]}")
        if k == "ptr":
            u = None if used is None else set()
            tgt = node[1]
            wrap = self._shape(tgt) in ("func", "array")
            out = self.decl(tgt, f"(*{name})" if wrap else "*" + name, u, depth)
            if used is not None:                             # behind a pointer a tag needs no definition
                used |= {(a, b, False) for a, b, _c in u}
            return out
        if k == "func":
            return self.decl(node[1], name + "()", used, depth)
        if k == "array":
            return self.decl(node[2], f"{name}[{node[1]}]", used, depth)
        if k == "enum":
            return put("enum { " + ", ".join(f"{n} = {v}" for n, v in node[1]) + " }")
        if k in ("struct", "union"):
            return put(k + " " + self.body(node, used, depth))
        return put("/* ? */ int")

    def _shape(self, node):
        while node[0] == "ref" and node[1] not in self.name:
            node = self.t.get(node[1], ("void",))
        return node[0]

    def _is_ptr(self, node):
        return self._shape(node) == "ptr"

    def body(self, node, used=None, depth=0, attrs=()):
        """The braces and members; attrs: {member index: text to put before its semicolon}"""
        ind = "    " * (depth + 1)
        out = ["{"]
        for i, (n, typ, off, size) in enumerate(node[2]):
            full = self.bits(typ)
            bf = f" : {size}" if full and size != full and node[0] == "struct" and self._shape(typ) not in ("array", "struct", "union") else ""
            line = f"{ind}{self.decl(typ, n, used, depth + 1)}{bf}{attrs[i] if i in attrs else ''};"
            out.append(f"{line:<52}// 0x{off // 8:X}" if depth == 0 and node[0] == "struct" else line)
        return "\n".join(out + ["    " * depth + "}"])


Func = collections.namedtuple("Func", "name addr static ret params locals header")     # header: the one that defines it, or ""


def is_own(folder, name):
    """Is it a file of this project? name: as mdebug_files gives it"""
    return folder.startswith("X:") and name[1:2] != ":" and name.endswith(".c")


def units(elf):
    """(file name, compile folder, start address, Types, [type records], [Func],
    [(variable, type, scope, address)])   scope: "" for a global, "file" or "function" for a static

    A record this reader can't parse (a few C++ library files) is skipped."""
    for fname, adr, recs in mdebug_files(elf):
        ty, order, funcs, glob, cur, src, folder = Types(), [], [], [], None, fname, ""
        header = ""
        for code, value, s in recs:
            if code is None:
                continue
            if code == N_SOL:
                header = game_source(folder, s) or s
                header = "" if header == src else header
            if code == N_SO and s:
                if s.endswith("/"):
                    folder = s
            m = re.match(r"([^:]*):([A-Za-z(\d])", s) if ":" in s else None
            if not m:
                continue
            try:
                n, c = m.groups()
                at = m.end() - 1
                if code == N_LSYM and c in "tT":
                    order.append(ty.define(s))
                elif code == N_FUN and c in "Ff":
                    node, _ = ty.parse(s, at + 1)
                    cur = Func(n, value, c == "f", node, [], [], header)
                    funcs.append(cur)
                elif code == N_PSYM and cur and c == "p":
                    cur.params.append((n, ty.parse(s, at + 1)[0], struct.unpack("<i", struct.pack("<I", value))[0]))
                elif code == N_LSYM and cur and (c.isdigit() or c == "("):
                    cur.locals.append((n, ty.parse(s, at)[0], struct.unpack("<i", struct.pack("<I", value))[0]))
                elif code == N_RSYM and c == "P":                    # a parameter's register home; can define its type
                    node, _ = ty.parse(s, at + 1)
                    if cur and all(p[0] != n for p in cur.params):  # an inline function's: this is its only record
                        cur.params.append((n, node, None))
                elif code == N_RSYM and cur and c == "a":            # a structure passed by value, as the old compiler records it
                    cur.params.append((n, ty.parse(s, at + 1)[0], None))
                elif code == N_RSYM and cur and c == "r":
                    cur.locals.append((n, ty.parse(s, at + 1)[0], None))
                elif code in (N_GSYM, N_STSYM, N_LCSYM) and c in "GSV":
                    node, _ = ty.parse(s, at + 1)
                    glob.append((n, node, {"G": "", "S": "file", "V": "function"}[c], value))
            except (ValueError, IndexError, AttributeError, KeyError):
                continue
        yield src, folder, adr, ty, order, funcs, glob
