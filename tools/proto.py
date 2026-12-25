"""The prototype's version of a function, to start from: proto.py NAME...   (-a: with its asserts, whose texts name conditions and constants)

The prototype of 2002-09-23 has a decompilation of its own, https://github.com/lemiur/xgra-prototype-decomp. HH_PROTOTYPE names the
folder with its clone; the default is xgra-decomp next to this project. It was built without
optimisation and with asserts; this release has none of them, so they are left out here."""
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(os.environ.get("HH_PROTOTYPE") or os.path.join(os.path.dirname(ROOT), "xgra-decomp"), "src")
BANNER = re.compile(r"^/\*\n=+\n([^\n]*)\n(?:[^\n]*\n)*?=+\n(?:[^\n]*\n)*?\*/\n", re.M)


def without_asserts(text):
    out, i = [], 0
    for m in re.finditer(r"^[ \t]*UASSERT(?:TEXT)?\(", text, re.M):
        if m.start() < i:
            continue
        depth, k, quote = 0, m.end() - 1, None
        while True:                                          # to the bracket that closes it
            c = text[k]
            if quote:
                if c == "\\":
                    k += 1
                elif c == quote:
                    quote = None
            elif c in "\"'":
                quote = c
            elif c in "()":
                depth += 1 if c == "(" else -1
                if not depth:
                    break
            k += 1
        out.append(text[i:m.start()])
        i = text.index("\n", k) + 1
    return re.sub(r"\n\n\n+", "\n\n", re.sub(r"\{\n\n+", "{\n", "".join(out) + text[i:]))


def functions(text):
    """[(name, its banner and code)]"""
    found = list(BANNER.finditer(text))
    out = []
    for a, b in zip(found, found[1:] + [None]):
        body = text[a.start():b.start() if b else len(text)]
        end = re.search(r"^\}[^\n]*\n", body, re.M)
        out.append((a[1].strip(), body[:end.end()] if end else body))
    return out


def main():
    want = [a for a in sys.argv[1:] if a != "-a"]
    if not want:
        print(__doc__)
        return
    missing = set(want)
    for top, _dirs, files in os.walk(SRC):
        for name in sorted(files):
            with open(os.path.join(top, name), encoding="utf-8") as f:
                text = f.read()
            for n, code in functions(text if "-a" in sys.argv else without_asserts(text)):
                if n in want:
                    missing.discard(n)
                    print("//", os.path.relpath(os.path.join(top, name), SRC).replace("\\", "/"))
                    print(code)
    for n in want:
        if n in missing:
            print(f"// {n}: the prototype doesn't have it")


if __name__ == "__main__":
    main()
