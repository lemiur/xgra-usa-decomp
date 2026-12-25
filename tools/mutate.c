// mutate.c -- does the comparison notice mistakes?  Plants one in every function that matches, and runs match again.
//
//   mutate [-s DIR] [-n ROUNDS] [-r SEED] [-k DIR]
//
// Each round changes one thing in each matching function: a number, a float in its last place, one letter of a string,
// two case labels exchanged, another function or variable of the same type, or an operator. A changed function that
// still says MATCH is printed. It may be harmless (code that is never reached), so read it; anything else is a hole in
// the comparison. -k keeps the changed sources in DIR, to run compare.py on them.

#include <math.h>
#include <sys/stat.h>
#include <sys/wait.h>

#include "elf.h"

enum { NUMBER, FLOAT, STRING, CASES, NAME, OPERATOR, KINDS };

static const char *const kind_name[KINDS] = {"number", "float", "string", "case labels", "name", "operator"};

typedef struct {
    int at, len;                                             // in the file
    int kind;
    int other;                                               // the second label of an exchange, or -1
    int other_len;
} Spot;

typedef struct {
    char *unit, *name;
} Func;

typedef struct {
    const char *name, *type;                                 // the declaration with the name taken out
} Known;

typedef struct {
    const char *unit, *func;
    int kind, line, state;                                   // state: 0 not judged, 1 differs, 2 match
    char was[64], now[64];
} Change;

static Known *known;
static int nknown;
static uint64_t seed = 1;

static uint32_t pick(uint32_t n)
{
    seed = seed * 6364136223846793005ull + 1442695040888963407ull;
    return n ? (uint32_t) (seed >> 33) % n : 0;
}

static int is_word(char c)
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
}

static const Known *lookup(const char *s, int n)
{
    for (int i = 0; i < nknown; i++) {
        if (!strncmp(known[i].name, s, (size_t) n) && !known[i].name[n]) {
            return &known[i];
        }
    }
    return NULL;
}

static void load_known(void)
{
    static const char *const table[] = {"functions", "variables"};
    known = xalloc(8000 * sizeof *known);
    for (int t = 0; t < 2; t++) {
        int n;
        HhRow *r = hh_table(table[t], &n);
        for (int i = 0; i < n && nknown < 8000; i++) {
            const char *at = r[i].is_static ? NULL : strstr(r[i].text, r[i].name);
            if (at) {
                char *type = strdup(r[i].text), *out = type + (at - r[i].text);
                strcpy(out, at + strlen(r[i].name));
                char *q = t == 0 && !strstr(at, "(*") ? strchr(type, '(') : NULL, *to = q;
                for (char *p = q; p && *p; p++) {            // the parameters' types matter, not their names: leave out a word before , or )
                    char *end = p;
                    while (is_word(*end)) {
                        end++;
                    }
                    if (end > p && (p[-1] == ' ' || p[-1] == '*') && (*end == ',' || *end == ')')) {
                        p = end;
                    }
                    for (; end > p; p++) {
                        *to++ = *p;
                    }
                    *to++ = *p;
                }
                if (to) {
                    *to = 0;
                }
                known[nknown++] = (Known) {r[i].name, type};
            }
        }
    }
}

// Everything in text[from, to) that could be changed.
static int find_spots(const char *t, int from, int to, Spot *spot, int max)
{
    int n = 0, cases[64][2], ncases = 0;
    for (int i = from; i < to && n < max; i++) {
        if (t[i] == '/' && t[i + 1] == '/') {
            while (i < to && t[i] != '\n') {
                i++;
            }
        } else if (t[i] == '/' && t[i + 1] == '*') {
            while (i < to && !(t[i] == '*' && t[i + 1] == '/')) {
                i++;
            }
        } else if (t[i] == '\'') {
            for (i++; t[i] != '\''; i++) {
                i += t[i] == '\\';
            }
        } else if (t[i] == '"') {
            int start = ++i, plain = -1;
            for (; t[i] != '"'; i++) {
                if (t[i] == '\\') {
                    i++;
                } else if (is_word(t[i])) {
                    plain = i;                               // the last ordinary letter
                }
            }
            if (plain >= start) {
                spot[n++] = (Spot) {plain, 1, STRING, -1, 0};
            }
        } else if (t[i] >= '0' && t[i] <= '9') {
            int start = i, real = 0;
            while (is_word(t[i]) || t[i] == '.') {
                real |= t[i] == '.';
                i++;
            }
            int len = i - start;
            if (real && t[i - 1] == 'f') {
                spot[n++] = (Spot) {start, len, FLOAT, -1, 0};
            } else if (!real && len < 11) {
                int label = 0;
                if (start >= 5 && !strncmp(t + start - 5, "case ", 5) && t[i] == ':') {
                    label = 1;
                    if (ncases < 64) {
                        cases[ncases][0] = start;
                        cases[ncases++][1] = len;
                    }
                }
                if (!label) {
                    spot[n++] = (Spot) {start, len, NUMBER, -1, 0};
                }
            }
            i--;
        } else if (is_word(t[i])) {
            int start = i;
            while (is_word(t[i])) {
                i++;
            }
            int member = start && (t[start - 1] == '.' || t[start - 1] == '>');
            if (!member && lookup(t + start, i - start)) {
                spot[n++] = (Spot) {start, i - start, NAME, -1, 0};
            }
            i--;
        } else if ((t[i] == '<' || t[i] == '>') && t[i - 1] == ' ' && (t[i + 1] == ' ' || (t[i + 1] == '=' && t[i + 2] == ' '))) {
            spot[n++] = (Spot) {i, t[i + 1] == '=' ? 2 : 1, OPERATOR, -1, 0};
        } else if ((t[i] == '+' || t[i] == '-') && t[i - 1] == ' ' && t[i + 1] == ' ') {
            spot[n++] = (Spot) {i, 1, OPERATOR, -1, 0};
        } else if ((t[i] == '=' || t[i] == '!') && t[i + 1] == '=' && t[i + 2] == ' ') {
            spot[n++] = (Spot) {i++, 2, OPERATOR, -1, 0};
        }
    }
    if (ncases > 1 && n < max) {
        int a = (int) pick((uint32_t) ncases), b = (a + 1 + (int) pick((uint32_t) ncases - 1)) % ncases;
        if (a > b) {
            int x = a;
            a = b;
            b = x;
        }
        const char *leave = strstr(t + cases[a][0], "break;"), *go = strstr(t + cases[a][0], "return"), *second = t + cases[b][0];
        if ((leave && leave < second) || (go && go < second)) {        // not two labels of the same arm
            spot[n++] = (Spot) {cases[a][0], cases[a][1], CASES, cases[b][0], cases[b][1]};
        }
    }
    return n;
}

// What to write in place of a spot. 0 when there is nothing suitable.
static int replacement(const char *t, const Spot *s, char *out, size_t room)
{
    char was[64];
    snprintf(was, sizeof was, "%.*s", s->len, t + s->at);
    if (s->kind == NUMBER) {
        snprintf(out, room, "%ld", strtol(was, NULL, 0) + 1);
    } else if (s->kind == FLOAT) {
        float f = strtof(was, NULL), next = f == 0 ? 0.001f : nextafterf(f, INFINITY);     // the compiler takes denormals for zero
        snprintf(out, room, strpbrk((sprintf(was, "%.9g", next), was), ".e") ? "%.9gf" : "%.9g.0f", next);
    } else if (s->kind == STRING) {
        snprintf(out, room, "%c", was[0] == 'z' ? 'y' : was[0] == 'Z' ? 'Y' : was[0] == '9' ? '8' : was[0] + 1);
    } else if (s->kind == NAME) {
        const Known *k = lookup(was, s->len);
        int from = (int) pick((uint32_t) nknown);
        for (int i = 0; i < nknown; i++) {
            const Known *o = &known[(from + i) % nknown];
            if (strcmp(o->name, k->name) && !strcmp(o->type, k->type)) {
                snprintf(out, room, "%s", o->name);
                return 1;
            }
        }
        return 0;
    } else if (s->kind == OPERATOR) {
        static const char *const swap[][2] = {{"<", "<="}, {"<=", "<"}, {">", ">="}, {">=", ">"}, {"+", "-"}, {"-", "+"}, {"==", "!="}, {"!=", "=="}};
        for (int i = 0; i < 8; i++) {
            if (!strcmp(swap[i][0], was)) {
                snprintf(out, room, "%s", swap[i][1]);
            }
        }
    }
    return 1;
}

// Run match on a source folder and hand each of its lines to `each`.
static void run_match(const char *dir, void (*each)(char *line))
{
    char command[9000], line[4000];
    snprintf(command, sizeof command, "'%s' -s '%s' 2>&1", hh_shared("build/bin/match"), dir);
    FILE *p = popen(command, "r");
    if (!p) {
        die("can't run %s", command);
    }
    while (fgets(line, sizeof line, p)) {
        each(line);
    }
    pclose(p);
}

static Func *funcs;
static int nfuncs;
static Change *changes;
static int nchanges;

static void base_line(char *line)
{
    char unit[300], name[300];
    if (sscanf(line, " MATCH %299s %299s", unit, name) == 2) {
        funcs = realloc(funcs, (size_t) (nfuncs + 1) * sizeof *funcs);
        funcs[nfuncs++] = (Func) {strdup(unit), strdup(name)};
    }
}

static void changed_line(char *line)
{
    char word[16], unit[300], name[300];
    if (sscanf(line, " %15s %299s %299s", word, unit, name) == 3 && (!strcmp(word, "MATCH") || !strcmp(word, "DIFFERS"))) {
        for (int i = 0; i < nchanges; i++) {
            if (!strcmp(changes[i].func, name) && !strcmp(changes[i].unit, unit)) {
                changes[i].state = word[0] == 'M' ? 2 : 1;
            }
        }
    }
}

static void write_changed(const char *dir, const char *unit, const char *from, const char *to)
{
    char path[9000];
    snprintf(path, sizeof path, "%s/%s", dir, unit);
    for (char *p = path + 1; (p = strchr(p, '/')); p++) {
        *p = 0;
        mkdir(path, 0755);
        *p = '/';
    }
    FILE *f = fopen(path, "wb");
    if (!f) {
        die("can't write %s", path);
    }
    fwrite(from, 1, (size_t) (to - from), f);
    fclose(f);
}

// Change one thing in each matching function of a file and write the result.
static void change_file(const char *source, const char *dir, const char *unit)
{
    char path[9000];
    size_t size;
    snprintf(path, sizeof path, "%s/%s", source, unit);
    char *t = read_file(path, &size);
    if (!t) {
        die("can't read %s", path);
    }
    char *out = xalloc(size + 100000), *o = out;
    int copied = 0;
    static Spot spot[20000];
    for (int i = 0; i + 2 < (int) size; i++) {
        if (t[i] != '\n' || t[i + 1] != '{' || (t[i + 2] != '\n' && t[i + 2] != '\r')) {
            continue;
        }
        int head = i, end = i + 2, name = -1;                // the line above the brace is the function's header
        while (head && t[head - 1] != '\n') {
            head--;
        }
        for (char *e = strstr(t + i, "\n}"); e; e = NULL) {
            end = (int) (e - t);
        }
        int line = 1;
        for (int k = 0; k < nfuncs; k++) {
            const char *p = strcmp(funcs[k].unit, unit) ? NULL : strstr(t + head, funcs[k].name);
            size_t n = strlen(funcs[k].name);
            if (p && p < t + i && p[n] == '(' && !is_word(p[-1])) {
                name = k;
            }
        }
        if (name < 0) {
            continue;
        }
        int n = find_spots(t, i + 2, end, spot, 20000), have[KINDS] = {0}, kinds = 0, want = 0;
        for (int k = 0; k < n; k++) {
            kinds += !have[spot[k].kind]++;
        }
        if (!n) {
            continue;
        }
        for (int skip = (int) pick((uint32_t) kinds), k = 0; k < KINDS; k++) {        // each kind is as likely as another
            if (have[k] && skip-- == 0) {
                want = k;
            }
        }
        const Spot *s = NULL;
        for (int skip = (int) pick((uint32_t) have[want]), k = 0; k < n; k++) {
            if (spot[k].kind == want && skip-- == 0) {
                s = &spot[k];
            }
        }
        char now[128] = "";
        if (!s || !replacement(t, s, now, sizeof now)) {
            continue;
        }
        for (int k = 0; k < s->at; k++) {
            line += t[k] == '\n';
        }
        Change *c = &changes[nchanges++];
        *c = (Change) {funcs[name].unit, funcs[name].name, s->kind, line, 0, "", ""};
        snprintf(c->was, sizeof c->was, "%.*s", s->len, t + s->at);
        if (s->kind == CASES) {
            snprintf(now, sizeof now, "%.*s", s->other_len, t + s->other);
        }
        snprintf(c->now, sizeof c->now, "%.63s", now);
        o = mempcpy(o, t + copied, (size_t) (s->at - copied));
        o = stpcpy(o, now);
        copied = s->at + s->len;
        if (s->kind == CASES) {
            o = mempcpy(o, t + copied, (size_t) (s->other - copied));
            o = stpcpy(o, c->was);
            copied = s->other + s->other_len;
        }
    }
    o = mempcpy(o, t + copied, size - (size_t) copied);
    write_changed(dir, unit, out, o);
    free(out);
    free(t);
}

int main(int argc, char **argv)
{
    const char *source = "src", *keep = NULL;
    int rounds = 3, total[KINDS][4] = {{0}};
    for (int i = 1; i < argc; i++) {
        if (i + 1 < argc && !strcmp(argv[i], "-s")) {
            source = argv[++i];
        } else if (i + 1 < argc && !strcmp(argv[i], "-n")) {
            rounds = atoi(argv[++i]);
        } else if (i + 1 < argc && !strcmp(argv[i], "-r")) {
            seed = strtoull(argv[++i], NULL, 0) * 2 + 1;
        } else if (i + 1 < argc && !strcmp(argv[i], "-k")) {
            keep = argv[++i];
        } else {
            printf("mutate [-s DIR] [-n ROUNDS] [-r SEED] [-k DIR]\n");
            return 2;
        }
    }
    source = hh_path(source);
    load_known();
    run_match(source, base_line);
    printf("%d functions match in %s\n", nfuncs, source);
    changes = xalloc((size_t) nfuncs * sizeof *changes + 1);
    for (int round = 1; round <= rounds; round++) {
        char dir[4200] = "/dev/shm/hh-mutate.XXXXXX";
        if (keep) {
            snprintf(dir, sizeof dir, "%s/%d", hh_path(keep), round);
            mkdir(hh_path(keep), 0755);
            mkdir(dir, 0755);
        } else if (!mkdtemp(dir)) {
            die("can't make a folder in /dev/shm");
        }
        char headers[9000];                                  // the changed files need the headers next to them
        snprintf(headers, sizeof headers, "cd '%s' && find . -name '*.h' -o -name '*.inl' | xargs -r cp --parents -t '%s'", source, dir);
        if (system(headers)) {
            die("can't copy the headers of %s", source);
        }
        nchanges = 0;
        for (int i = 0; i < nfuncs; i++) {
            int first = 1;
            for (int k = 0; k < i; k++) {
                first &= strcmp(funcs[k].unit, funcs[i].unit) != 0;
            }
            if (first) {
                change_file(source, dir, funcs[i].unit);
            }
        }
        run_match(dir, changed_line);
        for (int i = 0; i < nchanges; i++) {
            const Change *c = &changes[i];
            total[c->kind][c->state]++;
            total[c->kind][3]++;
            if (c->state == 2) {
                printf("  STILL MATCHES  %s:%d %s: %s %s -> %s\n", c->unit, c->line, c->func, kind_name[c->kind], c->was, c->now);
            }
        }
        if (!keep && !strncmp(dir, "/dev/shm/hh-mutate.", 19)) {
            char command[4300];
            snprintf(command, sizeof command, "rm -rf -- '%s'", dir);
            if (system(command)) {
                printf("can't remove %s\n", dir);
            }
        }
    }
    int missed = 0;
    printf("%-12s %8s %8s %14s %8s\n", "changed", "tried", "noticed", "not compiled", "missed");
    for (int k = 0; k < KINDS; k++) {
        printf("%-12s %8d %8d %14d %8d\n", kind_name[k], total[k][3], total[k][1], total[k][0], total[k][2]);
        missed += total[k][2];
    }
    return missed != 0;
}
