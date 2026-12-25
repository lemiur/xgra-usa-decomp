"""Compile src/ with the original compiler: build.py [FILE.c ...]   (default: every file that changed)
                                         build.py --types          (check every struct's size and offsets)

The compiler and assembler are 32-bit Linux programs, so on Windows they run in WSL. They also fail on
WSL's /mnt drives, so each build works in a temporary folder on the Linux side. config/toolchain.json says
where they are; the HH_COMPILERS environment variable overrides its folder.

HH_GAME=NAME works on the release in games/NAME instead of the project's own. HH_SRC and HH_BUILD name another source and output folder than src and build. HH_JOBS is the number of files
compiled at once (default 6).

An object is only used while it belongs to the current source: it ends with a fingerprint of the source, the
headers and the compiler settings it was made from. Edited, failed or half-written builds never match it.
tools/cc.sh has the compile steps themselves."""
import hashlib
import io
import json
import os
import re
import shlex
import subprocess
import sys
import tarfile

TOP = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))          # has tools/
ROOT = os.path.join(TOP, "games", os.environ["HH_GAME"]) if os.environ.get("HH_GAME") else TOP       # the release's folder
SRC = os.path.join(ROOT, os.environ.get("HH_SRC") or "src")
BUILD = os.path.join(ROOT, os.environ.get("HH_BUILD") or "build")
HEADERS = (".h", ".inl")
SETTINGS = ("cc", "as", "cpp", "projects", "capitals", "cflags", "asflags", "floats", "loops", "ints", "varargs", "fastmath", "ownflags", "nosmall")       # of toolchain.json, for cc.sh
WARM_MINUTES = 15                 # how long WSL stays up after the last build; starting it again takes seconds
MARK = b"\n#HH "


def linux_path(path):
    path = path if re.match(r"[A-Za-z]:", path) else os.path.abspath(path)
    m = re.match(r"([A-Za-z]):[\\/](.*)", path)
    return f"/mnt/{m[1].lower()}/" + m[2].replace("\\", "/") if m else path


def tree(folder, ends):
    out = []
    for top, _dirs, files in os.walk(folder):
        out += [os.path.relpath(os.path.join(top, f), folder).replace("\\", "/") for f in files if f.endswith(ends)]
    return sorted(out)


def sources():
    return tree(SRC, ".c")


def obj_path(unit):
    return os.path.join(BUILD, "obj", unit[:-2] + ".o")


def toolchain():
    with open(os.path.join(ROOT, "config", "toolchain.json"), encoding="utf-8") as f:
        t = json.load(f)
    t["compilers"] = os.environ.get("HH_COMPILERS", t["compilers"])
    return t


def read(path):
    with open(path, "rb") as f:
        return f.read()


class Inputs:
    """The headers and settings every unit depends on, and each unit's fingerprint."""

    def __init__(self):
        self.tools = toolchain()
        self.files = {"include/" + n: read(os.path.join(ROOT, "include", n)) for n in tree(os.path.join(ROOT, "include"), HEADERS)}
        self.files.update({"src/" + n: self.recode(n, read(os.path.join(SRC, n))) for n in tree(SRC, HEADERS)})
        self.script = read(os.path.join(TOP, "tools", "cc.sh")).replace(b"\r\n", b"\n").decode("utf-8")
        with open(os.path.abspath(__file__), "rb") as f:         # this script writes part of each object
            self.script += "# " + hashlib.sha256(f.read()).hexdigest()
        self.common = hashlib.sha256(json.dumps(self.tools, sort_keys=True).encode() + hashlib.sha256(self.script.encode()).digest())
        for n, text in sorted(self.files.items()):
            self.common.update(f"{n} {len(text)}\n".encode() + text)

    def unit(self, unit):
        """(source text, fingerprint)"""
        text = self.recode(unit, read(os.path.join(SRC, unit)))
        h = self.common.copy()
        h.update(unit.encode() + b"\0" + text)
        return text, h.hexdigest()


    def recode(self, name, text):
        """src/ is UTF-8. The original's Japanese strings are Shift-JIS, so that is what the compiler gets."""
        try:
            return text.replace(b"\r\n", b"\n").decode("utf-8").encode(self.tools.get("encoding", "ascii"))
        except UnicodeError as e:
            raise SystemExit(f"{name}: not UTF-8, or a character that {self.tools.get('encoding', 'ascii')} does not have: {e}")


def fingerprint(path):
    try:
        data = read(path)
    except OSError:
        return None
    at = data.rfind(MARK)
    return json.loads(data[at + len(MARK):])["key"] if at >= 0 else None


def wsl(script, data=b""):
    """Run a bash script on the Linux side, with data on its standard input."""
    cmd = ["wsl.exe", "-e", "bash", "-s"] if os.name == "nt" else ["bash", "-s"]
    # the braces make bash read the whole script before running it, so what follows is left for tar
    r = subprocess.run(cmd, input=("{\n" + script + "\nexit\n}\n").encode() + data, capture_output=True)
    return r.returncode, r.stdout, r.stderr.replace(b"\0", b"").decode("utf-8", "replace").strip()


def keep_warm():
    """A shell line that keeps WSL running for a while. One small process, which ends by itself."""
    if os.name != "nt":
        return ""
    return f"""W=/tmp/hh-warm-$(id -u); touch "$W"          # whoever has the lock does the waiting (tools/match.c too)
setsid nohup flock -n "$W" bash -c 'while [ -n "$(find "$0" -mmin -{WARM_MINUTES})" ]; do sleep 30; done' "$W" >/dev/null 2>&1 </dev/null &"""


def settings(t):
    """The lines that hand toolchain.json to tools/cc.sh"""
    return f"compilers={t['compilers']}; " + "; ".join(f"{k}={shlex.quote(t.get(k, ''))}" for k in SETTINGS)


def check_types(name="check_types.c"):
    """Compile build/check_types.c, which only compiles when every size and offset in types.h is right."""
    t = toolchain()
    with open(os.path.join(TOP, "tools", "cc.sh"), encoding="utf-8") as f:
        script = f.read()
    script = f"""{script}
D=$(mktemp -d /dev/shm/hh.XXXXXX) || exit 2; trap 'rm -rf "$D"' EXIT; P={shlex.quote(linux_path(ROOT))}
{settings(t)}
hh_setup "$D" || exit 2
{keep_warm()}
cp "$P"/include/*.h "$P/build/{name}" "$D/"; cd "$D"
{{ if [ -n "$cpp" ]; then "$cpp" -E -I . -o check.i {name} && hh_cc1 check.i check.s; else "$cc" $cflags -S -o /dev/null {name}; fi; }} 2>&1 | grep -v warning; exit ${{PIPESTATUS[0]}}"""
    code, out, err = wsl(script)
    out = out.decode("utf-8", "replace")
    lines = read(os.path.join(ROOT, "build", name)).decode("utf-8").split("\n")
    errors = [int(m) for m in re.findall(re.escape(name) + r":(\d+): size of array", out)]
    for n in errors:
        print("wrong layout:", lines[n - 1])
    if code and not errors:
        print(out + err)
    total = len([l for l in lines if l.startswith(("SIZE(", "OFFS("))])
    print(f"{total - len(errors)} of {total} layout checks pass")
    return code == 0 and total > 0


def constants(asm):
    """What the compiler's output says about its data:
    {label: bytes} of every constant and variable, [labels] of the strings, {label: function} of statics inside one"""
    sizes, strings, owner = {}, [], {}
    label, data, before, waiting = None, False, False, []
    for line in asm.split("\n"):
        m = re.match(r"\t\.(\w+)[ \t]*(.*)", line)
        if m:
            word, rest = m.groups()
            if word == "previous":
                data, label = before, None
            elif word in ("text", "section", "data", "rdata", "sdata"):
                before = data
                data = word in ("data", "rdata", "sdata") or word == "section" and bool(re.match(r"\.s?(data|rdata|rodata|bss)", rest))
                label = None
            elif word in ("comm", "lcomm"):
                name, size = rest.split(",")[:2]
                sizes[name.strip()] = int(size)
            elif word == "ent":                              # GCC writes a function's statics just before the function
                owner.update((n, rest.strip()) for n in waiting)
                waiting = []
            elif label and word in ("ascii", "asciz", "string"):
                text = rest[rest.index('"') + 1:rest.rindex('"')]
                sizes[label] += len(re.sub(rb"\\([0-7]{1,3}|.)", b".", text.encode("latin-1"))) + (word != "ascii")
                strings.append(label)
            elif label and word in ("byte", "half", "word", "dword", "float", "double"):
                sizes[label] += {"byte": 1, "half": 2, "word": 4, "float": 4}.get(word, 8) * len(re.split(r",", re.split(r"[ \t]+#", rest)[0]))
            elif label and word == "space":
                sizes[label] += int(re.match(r"\d+", rest)[0])
        elif data and re.match(r"[$A-Za-z_][^ \t]*:", line):
            label = line[:line.index(":")]
            sizes[label] = 0
            if re.search(r"\.\d+$", label):
                waiting.append(label)
    return sizes, sorted(set(strings)), owner


def save(path, data):
    """Write a file so that nobody ever sees half of it."""
    os.makedirs(os.path.dirname(path), exist_ok=True)
    part = f"{path}.{os.getpid()}"
    with open(part, "wb") as f:
        f.write(data)
    os.replace(part, path)


def build(units=None):
    """Compile the given units, or every one whose object is missing or out of date.  -> True when all compiled"""
    inputs = Inputs()
    todo = {}
    for u in units or sources():
        text, key = inputs.unit(u)
        if units or fingerprint(obj_path(u)) != key:
            todo[u] = text, key
            if os.path.exists(obj_path(u)):
                os.remove(obj_path(u))               # a failed compile must not leave the old object behind
    if not todo:
        return True
    t = inputs.tools
    buf = io.BytesIO()                               # what is compiled is exactly what was fingerprinted
    with tarfile.open(fileobj=buf, mode="w", format=tarfile.USTAR_FORMAT) as tar:
        for name, text in list(inputs.files.items()) + [("src/" + u, v[0]) for u, v in todo.items()] + [("units", "".join(u + "\0" for u in todo).encode())]:
            info = tarfile.TarInfo(name)
            info.size = len(text)
            tar.addfile(info, io.BytesIO(text))
    script = f"""{inputs.script}
{settings(t)}
D=$(mktemp -d /dev/shm/hh.XXXXXX) || exit 2; trap 'rm -rf "$D"' EXIT
hh_setup "$D" || exit 2
{keep_warm()}
tar -x -C "$D" && cd "$D/src" && hh_links || exit 2
xargs -0 -P {int(os.environ.get('HH_JOBS') or 6)} -I UNIT bash -c 'hh_compile "$1"' _ UNIT < ../units
find . -type f \\( -name '*.o' -o -name '*.s' -o -name '*.log' \\) -printf '%P\\0' | tar -c --null -T - -f - """
    code, out, err = wsl(script, buf.getvalue())
    back = {}
    if code == 0:
        with tarfile.open(fileobj=io.BytesIO(out)) as tar:
            back = {m.name: tar.extractfile(m).read() for m in tar if m.isfile()}
    failed = []
    for u, (_text, key) in todo.items():
        stem = u[:-2]
        log = back.get(stem + ".log", b"").decode("utf-8", "replace").strip()
        if log:
            print(log)
        if stem + ".o" not in back or stem + ".sym.o" not in back:
            failed.append(u)
            continue
        sizes, strings, owner = constants(back[stem + ".s"].decode("latin-1"))
        extra = {"key": key, "object": len(back[stem + ".o"]), "symbolic": len(back[stem + ".sym.o"]), "sizes": sizes, "strings": strings, "owner": owner}
        save(obj_path(u), back[stem + ".o"] + back[stem + ".sym.o"] + MARK + json.dumps(extra).encode())
    if err:
        print(err)
    if failed:
        print("build failed: " + " ".join(failed[:10]) + (f" and {len(failed) - 10} more" if len(failed) > 10 else ""))
    else:
        print(f"compiled {len(todo)} file{'s' * (len(todo) != 1)}")
    return not failed


if __name__ == "__main__":
    if sys.argv[1:] == ["--types"]:
        sys.exit(0 if check_types() else 1)
    sys.exit(0 if build([re.sub(r"^src/", "", u.replace("\\", "/")) for u in sys.argv[1:]] or None) else 1)
