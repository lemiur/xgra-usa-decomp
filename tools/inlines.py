"""Which lines of the original each of our inline functions stands on: config/inlines.csv, from the functions that match.

The debug info doesn't name an inlined function, but it has the header's line for each instruction. In a function that matches, instruction N of our
object and of the original are the same one, so our header's function and the original's line belong together. Run it after compare.py; it reads
build/obj. `inlines.py --check` only says what doesn't fit: a line that two of our functions claim.

An inline function of a .c file is listed the same way, with that file in the place of the header, when the debug info doesn't name it. It must be sure
that the original's line isn't one of the function that contains it (show.inlined_lines). The last line of the output names those where it isn't: the
original has that code either in an inline function right in front of the only one that calls it, or in the function itself, and then ours is invented.
tools/show.py names the functions in its listings from the result, and tools/rules.c needs it for the headers (R18)."""
import collections
import csv
import json
import os
import re
import struct
import sys
import tempfile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import build
import compare
import show
import stabs

PATH = os.path.join(compare.ROOT, "config", "inlines.csv")


def our_functions(recorded):
    """{(file, line): function} for every inline function in our headers, and in our .c files for those that the debug info doesn't name"""
    out = {}
    for name in build.tree(build.SRC, build.HEADERS) + build.sources():
        with open(os.path.join(build.SRC, name), encoding="utf-8") as f:
            text = f.read().split("\n")
        cur = None
        for n, line in enumerate(text, 1):
            m = re.match(r"static inline .*?(\w+)\([^;]*$", line)
            cur = m[1] if m and (name, m[1]) not in recorded else cur
            if cur:
                out[name.lower(), n] = cur
            if line.startswith("}"):
                cur = None
    return out


def lines_at(records, start, size):
    """[(header, line)] for each instruction of a function"""
    at = {}
    for a, _j, kind, what in records:
        if kind == "line":
            at[a] = what
    out, now = [], (0, "")
    for a in range(start, start + size, 4):
        now = at.get(a, now)
        out.append(now)
    return out


def main():
    r = compare.Retail()
    theirs = show.cached_records(r.elf, compare.retail_path())
    ours, votes = our_functions(r.by_unit), collections.defaultdict(collections.Counter)
    sure, unsure = show.inlined_lines({int(f["address"], 16): f["file"] for f in r.funcs}, theirs), set()
    for unit in build.sources():
        path = build.obj_path(unit)
        if not os.path.exists(path):
            continue
        d = build.read(path)
        extra = json.loads(d[d.rfind(build.MARK) + len(build.MARK):])
        with tempfile.NamedTemporaryFile(delete=False) as f:
            f.write(d[:extra["object"]])
        parts = unit.split("/")
        records = show.debug_records(stabs.Elf(f.name), "X:/DEV/" + "/".join(parts[:3 if parts[0] == "XG4" else 2]) + "/")
        os.remove(f.name)
        obj = compare.Obj(unit, r)
        for name, start, size in obj.functions():
            state, _rows = obj.compare(name, start, size)
            f = r.by_unit.get((unit, name))
            if state != "match" or not f or start not in records:
                continue
            a, b = int(f["address"], 16), int(f["size"])
            for (l1, h1), (l2, h2) in zip(lines_at(theirs.get(a, []), a, b), lines_at(records[start], start, b)):
                if h1 and h2 and h1.lower() == h2.lower() and (h2.lower(), l2) in ours:
                    votes[h1, l1][ours[h2.lower(), l2]] += 1
                elif not h1 and not h2 and (unit.lower(), l2) in ours:
                    if l1 in sure.get(a, ()):
                        votes[unit, l1][ours[unit.lower(), l2]] += 1
                    else:
                        unsure.add((unit, ours[unit.lower(), l2]))
    spans = {}
    for (h, line), who in sorted(votes.items()):
        name = who.most_common(1)[0][0]
        lo, hi = spans.get((h, name), (line, line))
        spans[h, name] = min(lo, line), max(hi, line)
        if len(who) > 1:
            print(f"{h}:{line} is claimed by " + ", ".join(f"{n} ({k})" for n, k in who.most_common()))
    rows = sorted(([h, n, lo, hi] for (h, n), (lo, hi) in spans.items()), key=lambda x: (x[0], x[2]))
    for x, y in zip(rows, rows[1:]):
        if x[0] == y[0] and y[2] <= x[3]:
            print(f"{x[0]}: {x[1]} {x[2]}-{x[3]} and {y[1]} {y[2]}-{y[3]} overlap")
    if "--check" not in sys.argv:
        with open(PATH, "w", encoding="utf-8", newline="") as f:
            w = csv.writer(f, lineterminator="\n")
            w.writerow(["header", "name", "first", "last"])
            w.writerows(rows)
    unsure -= {(h, n) for h, n in spans}
    print(f"{len(rows)} inline functions" + ("; the lines don't prove " + ", ".join(f"{n} ({os.path.basename(u)})" for u, n in sorted(unsure)) if unsure else ""))


if __name__ == "__main__":
    main()
