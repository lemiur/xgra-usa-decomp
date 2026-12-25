// near.c -- find functions that are nearly the same, in this game and in its sibling releases
//
//   near NAME...            a function's near-twins, closest first, and what differs; then its version in each sibling
//   near all [N]            the N families that save the most work (default 40)
//   near families [N]       the same, with every member and what to change in the member it is best copied from
//   near siblings [NAME]    how many functions each sibling shares, and what differs where that can help
//   near check              test the comparison on every pair it would print
//
// Options: -v shows every difference and twin; -t N sets the similarity needed, in percent (default 80).
// The source folder is src, or HH_SRC. tools/near.conf lists the siblings, or the file HH_SIBLINGS names.

#include "near_game.h"
#include <dirent.h>
#include <sys/stat.h>

static int verbose, threshold = 80;

static int cmp_u32(const void *a, const void *b)
{
    uint32_t x = *(const uint32_t *) a, y = *(const uint32_t *) b;
    return x < y ? -1 : x > y;
}

static void sort_skeleton(Func *f)
{
    int n = 0;
    f->sorted = xalloc((size_t) f->body * 4);
    for (int i = 0; i < f->n; i++) {
        if (!f->ins[i].frame) {
            f->sorted[n++] = f->ins[i].skel;
        }
    }
    qsort(f->sorted, (size_t) n, 4, cmp_u32);
}

// ---------------------------------------------------------------- comparing two functions

typedef struct {
    int kind;
    const char *a, *b;
    int count, at[6];                                        // where, as instructions of b
} Change;

typedef struct {
    int a, na, b, nb;                                        // na instructions of A stand where nb of B are
} Hunk;

typedef struct {
    int exact;                                               // same instructions once addresses and offsets are left out
    int same;                                                // body instructions that line up
    int unexplained;                                         // words that differ although nothing named does
    int slots;                                               // stack operands that moved but keep their name
    int nops, rounded;                                       // between games: a nop more or less, and float constants that differ
                                                             //   in their last bit. Another assembler does both.
    Change *change, *move, *table;                           // other names or constants; members at another offset; variables with
    int nchange, nmove, ntable;                              //   the same name but other contents
    Hunk *hunk;
    int nhunk;
} Diff;

static int same_text(const Ins *x, const Ins *y)
{
    return x->kind == y->kind && (x->text == y->text || (x->text && y->text && !strcmp(x->text, y->text)));
}

// Line up two functions: map[i] is the instruction of b that i of a stands for, or -1.
static void align(const Func *a, const Func *b, int *map)
{
    int n = a->n, m = b->n, w = m + 1, same = n == m;
    for (int i = 0; same && i < n; i++) {
        same = a->ins[i].strict == b->ins[i].strict;
    }
    if (same) {
        for (int i = 0; i < n; i++) {
            map[i] = i;
        }
        return;
    }
    // The best path through the table. A pair scores 4, or 6 when the operands agree too; opening a gap costs 1.
    // Each cell keeps where it came from (0 pair, 1 skip a, 2 skip b) and whether those gaps continue (4, 8).
    enum { NEVER = -1000000 };
    uint8_t *from = malloc((size_t) (n + 1) * (size_t) w);
    int *row = malloc((size_t) w * sizeof *row), *up = malloc((size_t) w * sizeof *up);
    if (!from || !row || !up) {
        die("out of memory");
    }
    for (int j = 0; j < w; j++) {
        row[j] = j ? -1 : 0;
        up[j] = NEVER;
        from[j] = j > 1 ? 2 | 8 : 2;
    }
    for (int i = 1; i <= n; i++) {
        int diag = row[0], left = NEVER;
        uint8_t *fr = from + (size_t) i * (size_t) w;
        row[0] = -1;
        fr[0] = i > 1 ? 1 | 4 : 1;
        for (int j = 1; j < w; j++) {
            const Ins *x = &a->ins[i - 1], *y = &b->ins[j - 1];
            uint8_t how = 0, come = 0;
            if (up[j] >= row[j] - 1) {
                how |= 4;
            } else {
                up[j] = row[j] - 1;
            }
            if (left >= row[j - 1] - 1) {
                how |= 8;
            } else {
                left = row[j - 1] - 1;
            }
            int best = x->skel != y->skel ? NEVER : diag + (x->text && same_text(x, y) ? 6 : x->word == y->word ? 5 : 4);
            if (up[j] > best) {
                best = up[j];
                come = 1;
            }
            if (left > best) {
                best = left;
                come = 2;
            }
            diag = row[j];
            row[j] = best;
            fr[j] = how | come;
        }
    }
    int i = n, j = m, state = 0;
    memset(map, 0xFF, (size_t) n * sizeof *map);
    while (i > 0 || j > 0) {
        uint8_t how = from[(size_t) i * (size_t) w + (size_t) j];
        if (!state) {
            state = i == 0 ? 2 : j == 0 ? 1 : how & 3;
        }
        if (!state) {
            map[--i] = --j;
        } else if (state == 1) {
            i--;
            state = how & 4 ? 1 : 0;
        } else {
            j--;
            state = how & 8 ? 2 : 0;
        }
    }
    free(from);
    free(row);
    free(up);
}

static void add_change(Change **list, int *count, int kind, const char *a, const char *b, int at)
{
    for (int i = 0; i < *count; i++) {
        Change *c = &(*list)[i];
        if (c->kind == kind && !strcmp(c->a, a) && !strcmp(c->b, b)) {
            if (c->count < 6) {
                c->at[c->count] = at;
            }
            c->count++;
            return;
        }
    }
    GROW(*list, *count);
    (*list)[(*count)++] = (Change) {kind, a, b, 1, {at}};
}

// The value of one member or element, as C would write it.
static const char *value_text(const Game *g, Type *t, uint32_t addr)
{
    Type *r = real_type(&g->debug, t);
    int size = type_size(&g->debug, t);
    const uint8_t *p = size > 0 && size <= 8 ? elf_at(&g->elf, addr, (uint32_t) size) : NULL;
    if (!p) {
        return "?";
    }
    if (r->kind == K_POINTER) {
        return get32(p) ? describe(g, NULL, get32(p), 0, 1).text : "NULL";
    }
    const char *name = r->name ? r->name : "";
    if (!strcmp(name, "float")) {
        return float_text(get32(p));
    }
    uint64_t v = 0;
    memcpy(&v, p, (size_t) size);
    if (!strstr(name, "unsigned") && size < 8 && v >> (8 * size - 1)) {
        v |= ~0ull << (8 * size);
    }
    return v + 65536 < 131072 || size == 8 ? keepf("%lld", (long long) v) : keepf("0x%X", (unsigned) v);
}

// The same number, but for its last bits. European Tennis Pro's assembler rounds decimals down, and what the compiler
// folded from two such numbers is off by a little more.
static int nearly_equal(const char *a, const char *b)
{
    double x = strtod(a, NULL), y = strtod(b, NULL);
    return fabs(x - y) <= 4e-7 * fabs(x);
}

// Two variables with the same name: list the elements and members whose contents differ.
static void compare_contents(const Game *ga, DebugVar *va, const Game *gb, DebugVar *vb, Diff *d, int at)
{
    int size = var_size(ga, va), other = var_size(gb, vb), differ = 0, items = 0;
    for (int i = 0; i < d->ntable; i++) {
        if (d->table[i].count == (int) va->addr && d->table[i].at[1] == (int) vb->addr) {
            return;
        }
    }
    char list[900] = "", path[300];
    if (size != other) {
        snprintf(list, sizeof list, "%d bytes -> %d bytes", size, other);
        differ = 1;
    } else if (elf_at(&ga->elf, va->addr, (uint32_t) size) && elf_at(&gb->elf, vb->addr, (uint32_t) size)) {
        for (int off = 0; off < size;) {
            Type *t = member_path(&ga->debug, path, sizeof path, "", va->type, off, 0, 0);
            Type *u = member_path(&gb->debug, path, sizeof path, "", vb->type, off, 0, 0);
            int one = t && u ? type_size(&ga->debug, t) : 0;
            if (one <= 0) {
                off++;
                continue;
            }
            const char *x = value_text(ga, t, va->addr + (uint32_t) off), *y = value_text(gb, u, vb->addr + (uint32_t) off);
            items++;
            if (strcmp(x, y) && !(ga != gb && strchr(x, 'f') && strchr(y, 'f') && x[0] != '"' && nearly_equal(x, y))) {
                size_t len = strlen(list);
                if (differ < (verbose ? 1000 : 6)) {
                    snprintf(list + len, sizeof list - len, "%s%s%s%s -> %s", differ ? ", " : "", path[0] == '.' ? path + 1 : path, *path ? " " : "", x, y);
                }
                differ++;
            }
            off += one;
        }
        if (differ > (verbose ? 1000 : 6)) {
            size_t len = strlen(list);
            snprintf(list + len, sizeof list - len, ", ...");
        }
        if (differ) {
            snprintf(path, sizeof path, " (%d of %d)", differ, items);
            size_t len = strlen(list);
            snprintf(list + len, sizeof list - len, "%s", path);
        }
    }
    GROW(d->table, d->ntable);                               // kept even when equal, so that it is compared once
    d->table[d->ntable++] = (Change) {O_DATA, va->name, differ ? keep(list) : NULL, (int) va->addr, {at, (int) vb->addr, vb->in_function != NULL}};
}

static Diff compare(const Game *ga, const Func *a, const Game *gb, const Func *b)
{
    Diff d = {.exact = a->n == b->n};
    int *map = xalloc((size_t) (a->n + 1) * sizeof *map);
    align(a, b, map);
    for (int i = 0, j = 0; i <= a->n; i++, j++) {            // first the stretches that only one side has
        int i0 = i, j0 = j, nops = 1;
        while (i < a->n && map[i] < 0) {
            nops &= a->ins[i++].word == 0;
        }
        for (int to = i < a->n ? map[i] : b->n; j < to; j++) {
            nops &= b->ins[j].word == 0;
        }
        if (i == i0 && j == j0) {
            continue;
        }
        d.exact = 0;
        if (nops && ga != gb) {                              // left by the assembler, not by the source
            d.nops++;
            continue;
        }
        GROW(d.hunk, d.nhunk);
        d.hunk[d.nhunk++] = (Hunk) {i0, i - i0, j0, j - j0};
    }
    for (int i = 0; i < a->n; i++) {
        int j = map[i];
        if (j < 0) {
            continue;
        }
        const Ins *x = &a->ins[i], *y = &b->ins[j];
        const char *ta = x->text ? x->text : "(none)", *tb = y->text ? y->text : "(none)";
        d.same += !x->frame && !y->frame;
        d.exact &= x->strict == y->strict;
        if (x->kind == O_BRANCH) {
            int to = x->value >= 0 && x->value < a->n ? map[x->value] : -1, inside = to < 0;
            for (int k = 0; !inside && k < d.nhunk; k++) {   // a place that only one side has is listed as such
                inside = d.hunk[k].b <= y->value && y->value < d.hunk[k].b + d.hunk[k].nb;
            }
            if (to != y->value && !inside && !(d.nops && ga != gb && abs(to - y->value) == 1)) {
                add_change(&d.change, &d.nchange, O_BRANCH, "a branch", "the same branch to another place", j);
            }
        } else if (x->kind == O_TABLE && y->kind == O_TABLE) {
            int differ = strcmp(ta, tb) != 0;
            for (uint32_t k = 0; !differ; k++) {
                const uint8_t *p = elf_at(&ga->elf, (uint32_t) x->value + 4 * k, 4), *q = elf_at(&gb->elf, (uint32_t) y->value + 4 * k, 4);
                if (!p || !q || get32(p) - a->addr >= a->size || get32(q) - b->addr >= b->size) {
                    break;
                }
                int to = map[(get32(p) - a->addr) / 4];
                differ = to >= 0 && to != (int) ((get32(q) - b->addr) / 4);
            }
            if (differ) {
                add_change(&d.change, &d.nchange, O_TABLE, ta, strcmp(ta, tb) ? tb : "the same size, but cases lead elsewhere", j);
            }
        } else if (x->kind == O_PAIR && y->kind == O_PAIR) {
            // the other half of the address or constant says it
        } else if (ga != gb && x->kind == O_FLOAT && y->kind == O_FLOAT && nearly_equal(ta, tb)) {
            d.rounded += strcmp(ta, tb) != 0;
        } else if (ga != gb && !strncmp(ta, "double ", 7) && !strncmp(tb, "double ", 7) && nearly_equal(ta + 7, tb + 7)) {
            d.rounded += strcmp(ta, tb) != 0;
        } else if (!same_text(x, y)) {
            add_change(&d.change, &d.nchange, x->kind != O_NONE ? x->kind : y->kind, ta, tb, j);
        } else if (x->kind == O_GLOBAL) {
            DebugVar *va = var_at(ga, (uint32_t) x->value), *vb = var_at(gb, (uint32_t) y->value);
            if (va && vb && va != vb) {
                compare_contents(ga, va, gb, vb, &d, j);
            }
        } else if (x->word != y->word) {
            if (x->kind == O_MEMBER) {
                add_change(&d.move, &d.nmove, O_MEMBER, ta, keepf("0x%X -> 0x%X", x->value & 0xFFFF, y->value & 0xFFFF), j);
            } else if (x->kind == O_FRAME || x->kind == O_LOCAL) {
                d.slots++;
            } else if (x->kind != O_CALL && x->kind != O_STRING && x->kind != O_FLOAT && x->kind != O_DATA) {
                d.unexplained++;
            }
        }
    }
    free(map);
    return d;
}

static void free_diff(Diff *d)
{
    free(d->change);
    free(d->move);
    free(d->table);
    free(d->hunk);
}

static int tables_differ(const Diff *d)
{
    int n = 0;
    for (int i = 0; i < d->ntable; i++) {
        n += d->table[i].b != NULL;
    }
    return n;
}

// ---------------------------------------------------------------- which functions are in src

// Blank out comments, strings and preprocessor lines, keeping every line break.
static void blank(char *s)
{
    int start = 1;
    while (*s) {
        char *end = s;
        if (start && *s == '#') {
            while (*end && *end != '\n') {
                end += end[0] == '\\' && end[1] ? 2 : 1;
            }
        } else if (s[0] == '/' && s[1] == '/') {
            end = s + strcspn(s, "\n");
        } else if (s[0] == '/' && s[1] == '*') {
            end = strstr(s + 2, "*/");
            end = end ? end + 2 : s + strlen(s);
        } else if (*s == '"' || *s == '\'') {
            for (end = s + 1; *end && *end != *s && *end != '\n';) {
                end += end[0] == '\\' && end[1] ? 2 : 1;
            }
            end += *end == *s;
        } else {
            start = *s == '\n' || (start && isspace((unsigned char) *s));
            s++;
        }
        for (; s < end; s++) {
            if (*s != '\n') {
                *s = ' ';
            }
        }
    }
}

// Does the compiled function equal the original outside the fields the linker fills in? Where those point is for
// compare.py to decide.
static int compiled_state(const Game *g, const Func *f, const char *src, const char *unit)
{
    struct stat obj, text;
    const char *build = getenv("HH_BUILD");
    const char *path = keepf("%s/obj/%.*s.o", hh_path(build && *build ? build : "build"), (int) strlen(unit) - 2, unit);
    Elf e;
    if (stat(path, &obj) || stat(src, &text) || obj.st_mtime < text.st_mtime || !elf_open(&e, path)) {
        return NOT_COMPILED;
    }
    const ElfSymbol *s = elf_symbol(&e, f->name);
    const ElfSection *t = elf_section(&e, ".text"), *r = elf_section(&e, ".rel.text");
    const uint8_t *want = elf_at(&g->elf, f->addr, f->size);
    int state = DIFFERS;
    if (s && t && want && s->type == ELF_FUNC && s->size == f->size && s->addr + s->size <= t->size) {
        const uint8_t *ours = e.data + t->offset + s->addr;
        uint32_t *mask = xalloc(f->size);
        for (uint32_t k = 0; r && k + 8 <= r->size; k += 8) {
            uint32_t off = get32(e.data + r->offset + k) - s->addr;
            if (off < s->size) {
                mask[off / 4] = e.data[r->offset + k + 4] == 4 ? 0x3FFFFFF : 0xFFFF;
            }
        }
        state = MATCHED;
        for (uint32_t k = 0; k < f->size / 4; k++) {
            if ((get32(ours + 4 * k) ^ get32(want + 4 * k)) & ~mask[k]) {
                state = DIFFERS;
            }
        }
        free(mask);
    }
    free(e.data);
    return state;
}

static void scan_source(Game *g, const char *folder, const char *rel)
{
    DIR *dir = opendir(keepf("%s/%s", folder, rel));
    for (struct dirent *en; dir && (en = readdir(dir));) {
        size_t len = strlen(en->d_name);
        const char *unit = keepf("%s%s%s", rel, *rel ? "/" : "", en->d_name);
        if (en->d_name[0] == '.') {
            continue;
        }
        if (len < 3 || strcmp(en->d_name + len - 2, ".c")) {
            scan_source(g, folder, unit);
            continue;
        }
        const char *path = keepf("%s/%s", folder, unit);
        char *text = read_file(path, NULL);
        if (!text) {
            continue;
        }
        blank(text);
        int depth = 0, line = 1;
        for (char *p = text; *p; p++) {
            line += *p == '\n';
            depth += (*p == '{') - (*p == '}');
            if (depth || !(isalpha((unsigned char) *p) || *p == '_')) {
                continue;
            }
            size_t word = strspn(p, "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz_0123456789");
            const char *name = keepf("%.*s", (int) word, p);
            p += word - 1;
            char *q = p + 1 + strspn(p + 1, " \t\r\n");
            if (*q == '(') {
                int level = 0;
                do {
                    level += (*q == '(') - (*q == ')');
                    q++;
                } while (*q && level);
                q += strspn(q, " \t\r\n");
                Func *f = *q == '{' ? find(g, name, unit) : NULL;
                if (f) {
                    f->source = keepf("%s:%d", unit, line);
                    f->state = compiled_state(g, f, path, unit);
                }
            }
        }
        free(text);
    }
    if (dir) {
        closedir(dir);
    }
}

static const char *state_text(const Func *f)
{
    static const char *const SAY[] = {"", "MATCHED", "in src but not matching", "in src, not compiled since its last change"};
    return f->source ? keepf("%s, %s", SAY[f->state], f->source) : "not written";
}

// ---------------------------------------------------------------- pairs and families

// The most body instructions two functions can have in common, whatever their order.
static int common(const Func *a, const Func *b)
{
    int i = 0, j = 0, n = 0;
    while (i < a->body && j < b->body) {
        uint32_t x = a->sorted[i], y = b->sorted[j];
        n += x == y;
        i += x <= y;
        j += y <= x;
    }
    return n;
}

typedef struct {
    int a, b;                                                // functions, by number
    int exact, same, changes, edits, similar;                // similar: percent of the longer body that lines up
    int saves;                                               // bytes
} Pair;

// What having one function's source saves on the other: the body bytes that line up, less one instruction for each
// name or constant to replace and each instruction to add or remove.
static Pair measure(const Game *g, int a, int b)
{
    const Func *x = &g->func[a], *y = &g->func[b];
    Diff d = compare(g, x, g, y);
    int longer = x->body > y->body ? x->body : y->body, edits = 0;
    for (int i = 0; i < d.nhunk; i++) {
        edits += d.hunk[i].na > d.hunk[i].nb ? d.hunk[i].na : d.hunk[i].nb;
    }
    Pair p = {a, b, d.exact, d.same, d.nchange, edits, longer ? 100 * d.same / longer : 0, 4 * (d.same - edits - d.nchange)};
    p.saves = p.saves < 0 ? 0 : p.saves;
    free_diff(&d);
    return p;
}

static int cmp_pair(const void *a, const void *b)
{
    const Pair *x = a, *y = b;
    return x->saves != y->saves ? y->saves - x->saves : x->a != y->a ? x->a - y->a : x->b - y->b;
}

static int close_enough(const Func *x, const Func *y, int percent)
{
    int longer = x->body > y->body ? x->body : y->body, shorter = x->body > y->body ? y->body : x->body;
    return longer && 100 * shorter >= percent * longer && 100 * common(x, y) >= percent * longer;
}

static Pair *all_pairs(const Game *g, int *count)
{
    Pair *list = NULL;
    int n = 0;
    for (int a = 0; a < g->nfunc; a++) {
        for (int b = a + 1; b < g->nfunc; b++) {
            if (close_enough(&g->func[a], &g->func[b], threshold)) {
                Pair p = measure(g, a, b);
                if (p.similar >= threshold && p.saves > 0) {
                    GROW(list, n);
                    list[n++] = p;
                }
            }
        }
    }
    if (n) {
        qsort(list, (size_t) n, sizeof *list, cmp_pair);
    }
    *count = n;
    return list;
}

static int root_of(int *up, int i)
{
    while (up[i] != i) {
        i = up[i] = up[up[i]];
    }
    return i;
}

typedef struct {
    int root, members, written, bytes, saves, exact, *member;
    Pair *link;                                              // the best way to get from one member to the next
    int nlink;
} Family;

static int cmp_family(const void *a, const void *b)
{
    const Family *x = a, *y = b;
    return x->saves != y->saves ? y->saves - x->saves : x->root - y->root;
}

// Group the functions along their best links. The saving counts one link for each member still to be written, except
// one member when nothing in the family is written yet.
static Family *families(const Game *g, const Pair *pair, int npair, int *count)
{
    size_t size = (size_t) g->nfunc * sizeof(int);
    int *up = xalloc(size), *tree = xalloc(size), *where = xalloc(size), n = 0, kept = 0;
    Family *list = NULL;
    for (int i = 0; i < g->nfunc; i++) {
        up[i] = tree[i] = i;
        where[i] = -1;
    }
    for (int i = 0; i < npair; i++) {
        up[root_of(up, pair[i].a)] = root_of(up, pair[i].b);
    }
    for (int i = 0; i < g->nfunc; i++) {
        int r = root_of(up, i);
        if (where[r] < 0) {
            GROW(list, n);
            list[n] = (Family) {.root = r, .exact = 1};
            where[r] = n++;
        }
        Family *f = &list[where[r]];
        GROW(f->member, f->members);
        f->member[f->members++] = i;
        f->bytes += (int) g->func[i].size;
        if (g->func[i].source) {                             // the written ones need no link between them
            f->written++;
            for (int k = 0; k < f->members - 1; k++) {
                if (g->func[f->member[k]].source) {
                    tree[root_of(tree, i)] = root_of(tree, f->member[k]);
                }
            }
        }
    }
    for (int i = 0; i < npair; i++) {                        // the pairs come best first: a greatest spanning tree
        int a = root_of(tree, pair[i].a), b = root_of(tree, pair[i].b);
        if (a != b) {
            Family *f = &list[where[root_of(up, pair[i].a)]];
            tree[a] = b;
            GROW(f->link, f->nlink);
            f->link[f->nlink++] = pair[i];
            f->exact &= pair[i].exact;
            f->saves += pair[i].saves;
        }
    }
    for (int i = 0; i < n; i++) {
        if (list[i].members > 1) {
            list[kept++] = list[i];
        }
    }
    qsort(list, (size_t) kept, sizeof *list, cmp_family);
    *count = kept;
    free(up);
    free(tree);
    free(where);
    return list;
}

// ---------------------------------------------------------------- printing

static int line_at(const Func *f, int i)
{
    int line = 0;
    for (int k = 0; f->debug && k < f->debug->nline && f->debug->line[k].addr <= f->addr + 4 * (uint32_t) i; k++) {
        line = f->debug->line[k].line;
    }
    return line;
}

static const char *places(const Func *f, const Change *c)
{
    char s[200] = "";
    int shown = verbose ? 6 : 3;
    for (int i = 0; i < c->count && i < shown; i++) {
        size_t len = strlen(s);
        snprintf(s + len, sizeof s - len, "%s+0x%X", i ? ", " : "", 4 * c->at[i]);
    }
    size_t len = strlen(s);
    if (c->count > shown) {
        snprintf(s + len, sizeof s - len, " and %d more", c->count - shown);
    } else if (c->count == 1) {
        snprintf(s + len, sizeof s - len, ", line %d", line_at(f, c->at[0]));
    }
    return keep(s);
}

// What a stretch of instructions is about: its calls, members, globals and constants, each once.
static const char *summary(const Func *f, int from, int count)
{
    char s[400] = "";
    int shown = 0;
    for (int i = from; i < from + count; i++) {
        const Ins *x = &f->ins[i];
        int seen = !x->text || x->kind == O_PAIR || x->kind == O_FRAME;
        for (int k = from; k < i && !seen; k++) {
            seen = same_text(x, &f->ins[k]);
        }
        if (!seen && shown++ < (verbose ? 30 : 8)) {
            size_t len = strlen(s);
            snprintf(s + len, sizeof s - len, "%s%s%s", len ? ", " : ": ", x->text, x->kind == O_CALL ? "()" : "");
        }
    }
    return keep(s);
}

// The same type, whether or not one release spells it with a typedef (u_char and unsigned char).
static int same_type(Type *x, Type *y)
{
    for (int depth = 0; depth < 12; depth++) {
        const char *p = type_name(x), *q = type_name(y);
        if (p && q && !strcmp(p, q)) {
            return 1;
        }
        x = real_type(NULL, x);
        y = real_type(NULL, y);
        if (!x || !y || x == y) {
            return x == y;
        }
        const char *a = x->kind == K_XREF ? x->xref_name : x->name, *b = y->kind == K_XREF ? y->xref_name : y->name;
        if (a && b) {
            return !strcmp(a, b);
        }
        if (x->kind != y->kind || x->count != y->count || x->size != y->size) {
            return 0;
        }
        if (x->kind != K_POINTER && x->kind != K_ARRAY && x->kind != K_FUNCTION) {
            return 1;
        }
        x = x->to;
        y = y->to;
    }
    return 1;
}

static int same_local(const Local *x, const Local *y)
{
    return !strcmp(x->name, y->name) && same_type(x->type, y->type);
}

static void print_locals(const Func *a, const Func *b)
{
    static const char *const WHAT[] = {"param", "local"};
    char x[300], y[300];
    if (!a->debug || !b->debug) {
        return;
    }
    declare(x, sizeof x, a->debug->result, "");
    declare(y, sizeof y, b->debug->result, "");
    if (!same_type(a->debug->result, b->debug->result)) {
        printf("       result   %s -> %s\n", x, y);
    }
    if (a->is_static != b->is_static) {
        printf("       function %s -> %s\n", a->is_static ? "static" : "global", b->is_static ? "static" : "global");
    }
    for (int what = 0; what < 2; what++) {
        const Local *la = what ? a->debug->local : a->debug->param, *lb = what ? b->debug->local : b->debug->param;
        int na = what ? a->debug->nlocal : a->debug->nparam, nb = what ? b->debug->nlocal : b->debug->nparam;
        if (na == nb) {
            for (int i = 0; i < na; i++) {
                declare(x, sizeof x, la[i].type, la[i].name);
                declare(y, sizeof y, lb[i].type, lb[i].name);
                if (!same_local(&la[i], &lb[i])) {
                    printf("       %-8s %s -> %s\n", WHAT[what], x, y);
                }
            }
            continue;
        }
        for (int side = 0; side < 2; side++) {
            for (int i = 0; i < (side ? nb : na); i++) {
                const Local *l = side ? &lb[i] : &la[i];
                int found = 0;
                declare(x, sizeof x, l->type, l->name);
                for (int k = 0; k < (side ? na : nb) && !found; k++) {
                    found = same_local(l, side ? &la[k] : &lb[k]);
                }
                if (!found) {
                    printf("       %-8s %s %s\n", WHAT[what], side ? "add" : "drop", x);
                }
            }
        }
    }
}

static int is_renamed_local(const Func *a, const Func *b, const Change *c)
{
    if (c->kind != O_LOCAL || !a->debug || !b->debug) {
        return 0;
    }
    for (int i = 0; i < a->debug->nparam && a->debug->nparam == b->debug->nparam; i++) {
        if (!strcmp(a->debug->param[i].name, c->a) && !strcmp(b->debug->param[i].name, c->b)) {
            return 1;
        }
    }
    for (int i = 0; i < a->debug->nlocal && a->debug->nlocal == b->debug->nlocal; i++) {
        if (!strcmp(a->debug->local[i].name, c->a) && !strcmp(b->debug->local[i].name, c->b)) {
            return 1;
        }
    }
    return 0;
}

// The other release may run at 50 frames a second instead of 60: say so when that explains a changed constant.
static const char *frame_rate(const Change *c)
{
    if (c->kind != O_NUMBER && c->kind != O_FLOAT) {
        return "";
    }
    double x = strtod(c->a, NULL), y = strtod(c->b, NULL);
    for (int extra = 0; extra <= 1 && x > 1; extra++) {
        double t = (x - extra) / 60;
        if (t > 0 && fabs(t - (y - extra) / 50) < 1e-6 * t) {
            return keepf("   = %.6g x frames per second%s", t, extra ? " + 1" : "");
        }
    }
    if (x && y && (fabs(x * 60 - y * 50) < 1e-5 * fabs(x * 60) || fabs(x * 3600 - y * 2500) < 1e-5 * fabs(x * 3600))) {
        int squared = fabs(x * 60 - y * 50) >= 1e-5 * fabs(x * 60);
        return keepf("   = %.6g / frames per second%s", x * (squared ? 3600 : 60), squared ? " squared" : "");
    }
    return "";
}

// Everything to change in A's source to get B's.
static void print_diff(const Func *a, const Func *b, const Diff *d, int between_games)
{
    int most = verbose ? 100000 : 24, shown = 0, hidden = 0;
    print_locals(a, b);
    for (int i = 0; i < d->nchange; i++) {
        const Change *c = &d->change[i];
        if (is_renamed_local(a, b, c)) {
            continue;
        }
        if (shown++ < most) {
            printf("       %-8s %s -> %s   (%s)%s\n", KIND[c->kind], c->a, c->b, places(b, c), between_games ? frame_rate(c) : "");
        } else {
            hidden++;
        }
    }
    for (int i = 0; i < d->ntable; i++) {
        const Change *c = &d->table[i];
        if (c->b) {
            printf("       %-8s %s has other contents: %s\n", c->at[2] ? "static" : "data", c->a, c->b);
        }
    }
    if (d->slots) {
        printf("       %-8s %d stack offset%s differ%s: the locals take other room\n", "frame", d->slots, d->slots == 1 ? "" : "s", d->slots == 1 ? "s" : "");
    }
    for (int i = 0; i < d->nmove; i++) {
        printf("       %-8s %s is at another offset: %s\n", "moved", d->move[i].a, d->move[i].b);
    }
    for (int i = 0; i < d->nhunk; i++) {
        const Hunk *h = &d->hunk[i];
        if (shown++ >= most) {
            hidden++;
            continue;
        }
        if (h->nb) {
            printf("       %-8s %d instruction%s at +0x%X, line %d%s\n", "add", h->nb, h->nb == 1 ? "" : "s", 4 * h->b, line_at(b, h->b), summary(b, h->b, h->nb));
        }
        if (h->na) {
            printf("       %-8s %d instruction%s at +0x%X of %s, line %d%s\n", h->nb ? "instead of" : "drop", h->na, h->na == 1 ? "" : "s", 4 * h->a, a->name, line_at(a, h->a),
                   summary(a, h->a, h->na));
        }
    }
    if (hidden) {
        printf("       ... %d more (-v shows them)\n", hidden);
    }
}

enum { S_SAME, S_LAYOUT, S_NAMES, S_CODE, S_ABSENT };

static int classify(const Diff *d)
{
    return d->nhunk ? S_CODE : d->nchange || d->slots ? S_NAMES : d->nmove ? S_LAYOUT : S_SAME;
}

static int declarations_differ(const Func *a, const Func *b)
{
    const DebugFunc *x = a->debug, *y = b->debug;
    if (!x || !y) {
        return 0;
    }
    int differ = x->nparam != y->nparam || x->nlocal != y->nlocal || a->is_static != b->is_static || !same_type(x->result, y->result);
    for (int i = 0; i < x->nparam && !differ; i++) {
        differ = !same_local(&x->param[i], &y->param[i]);
    }
    for (int i = 0; i < x->nlocal && !differ; i++) {
        differ = !same_local(&x->local[i], &y->local[i]);
    }
    return differ;
}

static void print_sibling(const Game *g, const Func *f, const Game *s)
{
    Func *o = find(s, f->name, f->file);
    if (!o) {
        printf("  %s: not in this release\n", s->title);
        return;
    }
    if (!o->ins) {
        analyse(s, o);
    }
    Diff d = compare(g, f, s, o);
    static const char *const SAY[] = {"identical apart from addresses", "the same source; a struct's layout differs", "the same code, but not the same names or constants",
                                      "the code differs"};
    int state = classify(&d);
    printf("  %s, 0x%08X, %u bytes%s%s: %s", s->title, o->addr, o->size, strcmp(o->file, f->file) ? ", in " : "", strcmp(o->file, f->file) ? o->file : "", SAY[state]);
    if (state == S_CODE) {
        int longer = f->body > o->body ? f->body : o->body;
        printf(" (%d%% alike)", longer ? 100 * d.same / longer : 100);
    }
    if (declarations_differ(f, o)) {
        printf("; its debug info differs");
    }
    if (tables_differ(&d)) {
        printf("; its data differs");
    }
    if (d.nops || d.rounded) {
        printf("; another assembler");
    }
    printf("\n");
    print_diff(f, o, &d, 1);
    free_diff(&d);
}

static void print_twins(const Game *g, const Func *f)
{
    Pair *list = NULL;
    int n = 0, percent = threshold, self = (int) (f - g->func), detailed = 0;
    for (; n == 0 && percent >= 50; percent -= 15) {
        for (int i = 0; i < g->nfunc; i++) {
            if (i != self && close_enough(&g->func[i], f, percent)) {
                Pair p = measure(g, i, self);
                if (p.similar >= percent && p.saves > 0) {
                    GROW(list, n);
                    list[n++] = p;
                }
            }
        }
    }
    if (!n) {
        printf("in this game: %s\n", f->body ? "nothing close" : "nothing to look up, the function is empty");
        return;
    }
    qsort(list, (size_t) n, sizeof *list, cmp_pair);
    printf("in this game, closest first (X -> Y: put Y where the twin has X):\n");
    for (int i = 0, matched = 0; i < n; i++) {
        const Pair *p = &list[i];
        const Func *t = &g->func[p->a];
        int first_match = t->state == MATCHED && !matched;
        matched |= t->state == MATCHED;
        if (i >= 8 && !verbose && !first_match) {
            continue;
        }
        printf("  %d. %s", i + 1, t->name);
        if (strcmp(t->file, f->file)) {
            printf(" (%s)", t->file);
        }
        printf("  [%s]  ", state_text(t));
        if (p->exact) {
            printf("the same code");
        } else {
            printf("%d%% alike, %u bytes", p->similar, t->size);
        }
        printf(", %d to replace, saves %d bytes\n", p->changes, p->saves);
        if (detailed < 3 || first_match || verbose) {
            Diff d = compare(g, t, g, f);
            print_diff(t, f, &d, 0);
            free_diff(&d);
            detailed++;
        }
    }
    if (n > 8 && !verbose) {
        printf("  %d in all (-v shows them)\n", n);
    }
    free(list);
}

static void print_families(const Game *g, int most, int details)
{
    int npair, n, functions = 0, bytes = 0, saves = 0, exact = 0;
    Pair *pair = all_pairs(g, &npair);
    Family *f = families(g, pair, npair, &n);
    printf("  saves   bytes  functions  written  code   files and members\n");
    for (int i = 0; i < n; i++) {
        functions += f[i].members;
        bytes += f[i].bytes;
        saves += f[i].saves;
        exact += f[i].exact;
        if (i >= most) {
            continue;
        }
        char files[300] = "", names[2000] = "";
        for (int k = 0; k < f[i].members; k++) {
            const Func *m = &g->func[f[i].member[k]];
            size_t len = strlen(files);
            if (!strstr(files, m->file) && len < 200) {
                snprintf(files + len, sizeof files - len, "%s%s", len ? ", " : "", m->file);
            }
            len = strlen(names);
            if (k < 4 && !details) {
                snprintf(names + len, sizeof names - len, "%s%s", k ? ", " : "", m->name);
            } else if (k == 4 && !details) {
                snprintf(names + len, sizeof names - len, ", ...");
            }
        }
        printf("%7d %7d  %9d  %7d  %s  %s: %s\n", f[i].saves, f[i].bytes, f[i].members, f[i].written, f[i].exact ? "same" : "near", files, names);
        for (int k = 0; details && k < f[i].members; k++) {
            const Func *m = &g->func[f[i].member[k]];
            printf("        %6u  %s  [%s]\n", m->size, m->name, state_text(m));
        }
        for (int k = 0; details && k < f[i].nlink; k++) {
            const Pair *p = &f[i].link[k];
            printf("          %s <-> %s: %s, %d to replace, saves %d\n", g->func[p->a].name, g->func[p->b].name,
                   p->exact ? "the same code" : keepf("%d%% alike", p->similar), p->changes, p->saves);
        }
    }
    printf("%d families, %d of them with the same code throughout: %d functions, %d bytes; writing one of each first saves %d bytes\n", n, exact, functions, bytes, saves);
}

static void print_siblings(const Game *g)
{
    for (int k = 0; k < nsibling; k++) {
        const Game *s = &sibling[k];
        int count[5] = {0}, bytes[5] = {0}, same_size = 0, debug = 0, data = 0, assembler = 0;
        printf("%s\n", s->title);
        for (int i = 0; i < g->nfunc; i++) {
            const Func *f = &g->func[i];
            Func *o = find(s, f->name, f->file);
            if (!o) {
                count[S_ABSENT]++;
                bytes[S_ABSENT] += (int) f->size;
                continue;
            }
            analyse(s, o);
            Diff d = compare(g, f, s, o);
            int state = classify(&d), declared = declarations_differ(f, o), tables = tables_differ(&d);
            count[state]++;
            bytes[state] += (int) f->size;
            same_size += o->size == f->size;
            debug += declared;
            data += tables > 0;
            assembler += state == S_SAME && (d.nops || d.rounded);
            if (verbose && (declared || tables || state == S_NAMES || state == S_CODE)) {
                printf(" %s\n", f->name);
                print_sibling(g, f, s);
            }
            free_diff(&d);
        }
        printf("  %5d functions, %8d bytes: identical apart from addresses\n", count[S_SAME], bytes[S_SAME]);
        if (assembler) {
            printf("  %5d of them have a nop more or less, or a float's last bit differs: another assembler, not another source\n", assembler);
        }
        printf("  %5d functions, %8d bytes: the same source, but a struct's layout differs\n", count[S_LAYOUT], bytes[S_LAYOUT]);
        printf("  %5d functions, %8d bytes: the same code with other names or constants\n", count[S_NAMES], bytes[S_NAMES]);
        printf("  %5d functions, %8d bytes: other code\n", count[S_CODE], bytes[S_CODE]);
        printf("  %5d functions, %8d bytes: not there\n", count[S_ABSENT], bytes[S_ABSENT]);
        printf("  %d have the same size; in %d the recorded parameters or locals differ; %d use a variable with other contents\n", same_size, debug, data);
    }
    if (!nsibling) {
        printf("no sibling executable found (tools/near.conf)\n");
    }
}

// Every word that differs between two functions must be accounted for by something the tool prints.
static int check(const Game *g)
{
    int npair, bad = 0, exact = 0, siblings = 0;
    Pair *pair = all_pairs(g, &npair);
    for (int i = 0; i < npair; i++) {
        Diff d = compare(g, &g->func[pair[i].a], g, &g->func[pair[i].b]);
        exact += pair[i].exact;
        if (d.unexplained) {
            bad++;
            printf("unexplained: %s, %s: %d words\n", g->func[pair[i].a].name, g->func[pair[i].b].name, d.unexplained);
        }
        free_diff(&d);
    }
    for (int k = 0; k < nsibling; k++) {
        for (int i = 0; i < g->nfunc; i++) {
            Func *o = find(&sibling[k], g->func[i].name, g->func[i].file);
            if (o) {
                analyse(&sibling[k], o);
                Diff d = compare(g, &g->func[i], &sibling[k], o);
                siblings++;
                if (d.unexplained) {
                    bad++;
                    printf("unexplained: %s in %s: %d words\n", o->name, sibling[k].title, d.unexplained);
                }
                free_diff(&d);
            }
        }
    }
    int named = 0, unnamed = 0;
    for (int i = 0; i < g->nfunc; i++) {
        for (int k = 0; k < g->func[i].n; k++) {
            named += g->func[i].ins[k].kind == O_MEMBER;
            unnamed += g->func[i].ins[k].kind == O_OFFSET;
        }
    }
    printf("%d operands reached through a pointer have a member's name, %d only an offset\n", named, unnamed);
    printf("%d pairs in this game (%d with the same code) and %d with the siblings compared; %d leave a difference unexplained\n", npair, exact, siblings, bad);
    return bad != 0;
}

int main(int argc, char **argv)
{
    static Game game;
    const char **word = xalloc((size_t) argc * sizeof *word);
    int nword = 0, status = 0;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "-v")) {
            verbose = 1;
        } else if (!strcmp(argv[i], "-t") && i + 1 < argc) {
            threshold = atoi(argv[++i]);
        } else {
            word[nword++] = argv[i];
        }
    }
    if (!nword || word[0][0] == '-') {
        printf("near NAME... | near all [N] | near families [N] | near siblings [NAME...] | near check      (-v: everything, -t N: percent)\n");
        return 2;
    }
    if (!load_game(&game, game_setting("name"), game_exe(), 0)) {
        die("%s", elf_error[0] ? elf_error : "the executable has no debug info");
    }
    for (int i = 0; i < game.nfunc; i++) {
        analyse(&game, &game.func[i]);
        sort_skeleton(&game.func[i]);
    }
    const char *src = getenv("HH_SRC");
    scan_source(&game, hh_path(src && *src ? src : "src"), "");
    if (!strcmp(word[0], "all") || !strcmp(word[0], "families")) {
        print_families(&game, nword > 1 ? atoi(word[1]) : 40, word[0][0] == 'f');
        return 0;
    }
    load_siblings("tools/near.conf");
    if (!strcmp(word[0], "check")) {
        return check(&game);
    }
    int only_siblings = !strcmp(word[0], "siblings");
    if (only_siblings && nword == 1) {
        print_siblings(&game);
        return 0;
    }
    for (int i = only_siblings; i < nword; i++) {
        const Func *f = find(&game, word[i], NULL);
        if (!f) {
            printf("%s: not one of the game's functions\n", word[i]);
            status = 1;
            continue;
        }
        printf("%s%s, 0x%08X, %u bytes, %s\n%s%s\n", i > only_siblings ? "\n" : "", f->file, f->addr, f->size, state_text(f), f->is_static ? "static " : "", f->prototype);
        if (!only_siblings) {
            print_twins(&game, f);
        }
        if (nsibling) {
            printf("in the siblings (X -> Y: here X, there Y):\n");
        }
        for (int k = 0; k < nsibling; k++) {
            print_sibling(&game, f, &sibling[k]);
        }
    }
    return status;
}
