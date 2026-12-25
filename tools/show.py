"""What is known about a function or a source file, to start writing it.

  show.py NAME                        prototype, locals with their registers, and the original instructions with source lines and names
  show.py XG4/CODE/main/src/Player.c  that file's variables and functions, in the original order

The game is optimised, so the lines are mixed. Each instruction has the line of the original source it belongs to; one from a header's inline
function has the header and, where config/inlines.csv knows it, the function; so has one from an inline function of the file itself. "{" and "}" are the blocks of the debug info: an inlined function is
one with its parameters, and so is a nested block with variables. A variable is followed by its register, by its place on the stack, or by "-" when the
compiler did without it. "> 0x..." is the target of a jump; "L" marks such a target."""
import bisect
import csv
import os
import pickle
import re
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import compare
import stabs

REG = "zero at v0 v1 a0 a1 a2 a3 t0 t1 t2 t3 t4 t5 t6 t7 s0 s1 s2 s3 s4 s5 s6 s7 t8 t9 k0 k1 gp sp fp ra".split()
FIRST_FLOAT = 38                  # the number of $f0 in the records: tools/game.h has it too


def register(n):
    return "$" + REG[n] if n < 32 else f"$f{n - FIRST_FLOAT}" if FIRST_FLOAT <= n < FIRST_FLOAT + 32 else "-"


def debug_records(elf, where=None):
    """{function address: [(address, order, kind, what)]}: its lines, blocks and variables, in the order of the records.
    kind "line": (line, header or ""); "var": (name, type text, place); "{" and "}"
    where: the folder that the file was compiled in, for one of our own objects, which name another"""
    sec = elf.sections[".mdebug"]
    d, base = elf.section(".mdebug"), sec[4]
    head = struct.unpack_from("<23I", d, 4)
    sym, strs, nfd, fds = head[8] - base, head[14] - base, head[17], head[18] - base
    out, starts = {}, []
    for i in range(nfd):
        adr, _rss, issb, _cb, isymb, csym = struct.unpack_from("<6I", d, fds + 72 * i)
        folder, own, header, ty, cur, long_one, last = "", None, "", stabs.Types(), None, "", adr
        for j in range(csym):
            iss, value, bits = struct.unpack_from("<III", d, sym + 12 * (isymb + j))
            idx = bits >> 12
            code = idx & 0xFF if idx & 0xFFF00 == 0x8F300 else None
            at = strs + issb + iss
            s = d[at:d.index(b"\0", at)].decode("latin-1") if iss != 0xFFFFFFFF else ""
            if code is not None:
                if s.endswith("\\"):
                    long_one += s[:-1]
                    continue
                s, long_one = long_one + s, ""
            if code == stabs.N_SO and s:
                if s.endswith("/"):
                    folder = where or s
                else:
                    own = stabs.game_source(folder, s)
                    if not own:
                        break
            elif code == stabs.N_SOL:
                name = stabs.game_source(folder, s) or s
                header = "" if name == own else name
            elif s.startswith("$LM") and idx != 0xFFFFF:
                out.setdefault("lines", []).append((value, j, "line", (idx, header)))
            elif code == stabs.N_FUN and re.match(r"[^:]*:[Ff]", s):
                try:
                    ty.parse(s, s.index(":") + 2)            # its type can be defined here
                except (ValueError, IndexError, AttributeError, KeyError):
                    pass
                cur = out.setdefault(value, [])
                starts.append(value)
            elif code in (stabs.N_LSYM, stabs.N_RSYM, stabs.N_PSYM, stabs.N_GSYM, stabs.N_STSYM, stabs.N_LCSYM):
                m = re.match(r"([^:]*):([A-Za-z(\d])", s)
                if not m:
                    continue
                n, c = m.groups()
                at = m.end() - (c.isdigit() or c == "(")
                try:
                    if c in "tT":
                        ty.define(s)
                        continue
                    node, _ = ty.parse(s, at)
                except (ValueError, IndexError, AttributeError, KeyError):
                    continue
                if cur is not None and code in (stabs.N_LSYM, stabs.N_RSYM, stabs.N_PSYM):
                    place = register(value) if code == stabs.N_RSYM else f"{struct.unpack('<i', struct.pack('<I', value))[0]:#x}"
                    cur.append((None, j, "par" if code == stabs.N_PSYM or c in "Pa" else "var", (n, ty.decl(node, n), place)))
            elif code in (stabs.N_LBRAC, stabs.N_RBRAC) and cur is not None:
                cur.append((value + adr, j, "{" if code == stabs.N_LBRAC else "}", None))
    starts.sort()
    for rec in sorted(out.pop("lines", []), key=lambda t: t[:2]):
        k = bisect.bisect_right(starts, rec[0]) - 1
        if k >= 0:
            out[starts[k]].append(rec)
    return out


def inlined_lines(files, records):
    """{function address: the lines of its own file that an inline function of that file gave}. files: {function address: file}

    The records don't mark such a line. This is the proof: a function's own lines are one stretch of the file, up to its last line. So a line isn't the
    function's own when another function has code from a line between the two. (That would also be so for an inline function with a record of its own that
    the other one calls, but then the two have lines in common, and such a pair isn't used.) An inline function right in front of the only function that
    calls it isn't found this way. The last record of each file is a line at the address of its first function, which has nothing to do with it."""
    lines, out = {}, {}
    for start, name in files.items():
        found = [(a, j, what) for a, j, kind, what in records.get(start, []) if kind == "line"]
        last = max(found)[1] if found else 0
        own = {what[0] for _a, j, what in found if not what[1] and j <= last}
        if own:
            lines.setdefault(name, []).append((start, own))
    for functions in lines.values():
        for start, own in functions:
            last = max(own)
            between = [n for _s, other in functions if not own & other for n in other if n < last]
            out[start] = {n for n in own if between and n < max(between)}
    return out


def cached_records(elf, exe):
    """debug_records(), kept in build/ because reading them takes seconds"""
    path = os.path.join(compare.ROOT, "build", "show.cache")
    key = (os.path.getsize(exe), os.path.getmtime(exe), os.path.getmtime(os.path.abspath(__file__)), os.path.getmtime(os.path.abspath(stabs.__file__)))
    try:
        with open(path, "rb") as f:
            have, records = pickle.load(f)
        if have == key:
            return records
    except (OSError, EOFError, pickle.PickleError, ValueError):
        pass
    records = debug_records(elf)
    os.makedirs(os.path.dirname(path), exist_ok=True)
    part = f"{path}.{os.getpid()}"
    with open(part, "wb") as f:
        pickle.dump((key, records), f)
    try:
        os.replace(part, path)
    except OSError:                                          # somebody else is reading it
        os.remove(part)
    return records


def inline_names():
    """{header: [(first line, last line, name)]} of config/inlines.csv"""
    out, path = {}, os.path.join(compare.ROOT, "config", "inlines.csv")
    if os.path.exists(path):
        with open(path, encoding="utf-8") as f:
            for row in csv.DictReader(f):
                out.setdefault(row["header"], []).append((int(row["first"]), int(row["last"]), row["name"]))
    return out


def listing(r, f, records):
    dis, base, size, inlines = compare.disassembler(), int(f["address"], 16), int(f["size"]), inline_names()
    code = r.elf.read(base, size)
    words = struct.unpack(f"<{size // 4}I", code)
    targets = {base + 4 * i + 4 + (compare.sext(w) << 2) for i, w in enumerate(words) if compare.is_branch(w)} | {(w & 0x3FFFFFF) << 2 for w in words if w >> 26 == 2}
    lines = {}
    for a, _j, kind, what in records:
        if kind == "line":
            lines.setdefault(a, []).append(what)
    opens, closes, waiting, depth = {}, {}, [], 0
    for a, _j, kind, what in records:
        if kind == "var":
            waiting.append(what)
        elif kind == "{":
            opens.setdefault(a, []).append((depth, waiting))
            waiting, depth = [], depth + 1
        elif kind == "}":
            depth -= 1
            closes.setdefault(a, []).append(depth)
    for n, text, place in [what for _a, _j, kind, what in records if kind == "par"]:
        print(f"    {text + ';':44s}// parameter {place}")
    for n, text, place in waiting:
        print(f"    {text + ';':44s}// {place}")

    def place_of(line, header):
        name = next((n for a, b, n in inlines.get(header or f["file"], []) if a <= line <= b), "")
        if not header:
            return f"{line}{' ' + name if name else ''}"
        return f"{os.path.basename(header)}:{line}{' ' + name if name else ''}"

    high, now = {}, ""
    for i, w in enumerate(words):
        a = base + 4 * i
        op, rs, rt, note = w >> 26, w >> 21 & 31, w >> 16 & 31, ""
        for deep in closes.get(a, []):
            print("   " + "  " * deep + "}")
        for deep, variables in opens.get(a, []):
            print("   " + "  " * deep + "{ " + "; ".join(f"{t} {p}" for _n, t, p in variables))
        here = lines.get(a, [])
        if here:
            now = place_of(*here[-1])
            skipped = [place_of(*x) for x in here[:-1] if x != here[-1]]
            now += f" [{', '.join(dict.fromkeys(skipped))}]" if skipped else ""
        if op == 3:
            note = r.name(w << 2 & 0xFFFFFFC)
        elif op == 15:
            high[rt] = (w & 0xFFFF) << 16
        elif op >= 9 and rs == 28:
            where = r.gp + compare.sext(w)
            note = r.name(where)
        elif op >= 9 and rs in high:
            note = r.at.get(high[rs] + compare.sext(w), "")
            if not note and r.elf.read(high[rs] + compare.sext(w), 4) is not None:
                note = f"0x{high[rs] + compare.sext(w):X}"
            where = high[rs] + compare.sext(w)
        written = rt if op >= 8 and op < 40 and op not in (15, 17, 18) else w >> 11 & 31 if op == 0 else None
        if written is not None:
            high.pop(written, None)
        if note and op == 49 and r.elf.read(where, 4):
            note += f" = {struct.unpack('<f', r.elf.read(where, 4))[0]:.9g}f"
        elif op == 15 and i + 1 < len(words):
            value = struct.unpack("<f", struct.pack("<I", (w & 0xFFFF) << 16))[0]
            nxt = next((x for x in words[i + 1:i + 8] if x >> 26 == 17 and x >> 21 & 31 == 4 and x >> 16 & 31 == rt), None)
            note = f"{value:.9g}f" if nxt is not None else ""
        print(f"{'L' if a in targets else ' '} {a:06x}  {dis(w, a).replace('$', ''):34s} {'; ' + note if note else '':38s} | {now}")
        now = '"' if now else ""
    for a in sorted(x for x in closes if x >= base + size):
        for deep in closes[a]:
            print("   " + "  " * deep + "}")


def main():
    want = sys.argv[1:]
    if not want:
        print(__doc__)
        return
    r = compare.Retail()
    names = {f["name"]: f for f in r.funcs}
    for arg in want:
        if arg.endswith(".c"):
            for v in compare.table("variables.csv"):
                if v["file"] == arg:
                    print(f"{v['address']}  {v['static'] + ' ' if v['static'] else ''}{v['declaration']};")
            for f in r.funcs:
                if f["file"] == arg:
                    print(f"{f['address']}  {f['size']:>6s} bytes  {f['static'] + ' ' if f['static'] else ''}{f['prototype']}")
        elif arg not in names:
            print(f"{arg}: not one of the game's functions")
    want = [a for a in want if a in names]
    if not want:
        return
    records = cached_records(r.elf, compare.retail_path())
    for name in want:
        for f in [f for f in r.funcs if f["name"] == name]:
            print(f"// {f['file']}  {f['address']}  {f['size']} bytes" + (f", from {f['header']}" if f["header"] else ""))
            print(f"{'static ' if f['static'] else ''}{f['prototype']}")
            listing(r, f, records.get(int(f["address"], 16), []))


if __name__ == "__main__":
    main()
