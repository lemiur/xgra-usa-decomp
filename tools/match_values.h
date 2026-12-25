// match_values.h -- which of a file's variables have an initial value in the source, and the order they are defined in
//
// Neither shows in a function's code, but both show in the debug records, and in where each variable ended up:
//   - A variable with an initial value is written where it is defined, so its record stands between those of the functions
//     around it, and the section keeps that order. `= 0` counts: the compiler treats it like any other value.
//   - One without a value waits for the end of the file: its record stands behind the last function. Among the statics
//     without a value, the order is that of their first declarations.
//   - So the records of a file's variables are in the order of their addresses, section by section. That was checked for all
//     1,394 variables of the game's own files. This is why records are compared here and not addresses.
//   - A `static inline` function waits for the end as well. Its record says nothing about the variables around it.
//
// The order of the globals without a value isn't compared: it is that of the headers, and ours are generated.

#ifndef MATCH_VALUES_H
#define MATCH_VALUES_H

#include "match_lines.h"

typedef struct {
    const Defined *mine, *theirs;
    int from, to;                                            // the place among the original's records, and among ours
    int moved;
} Placed;

static int is_function(const Defined *v)
{
    return v->kind == 'F';
}

// Mark the functions that the compiler put off to the end of the file: those of a header, and those with an earlier line
// than one before them.
static void find_late(const Debug *d, const char *file, char *late)
{
    int last = 0;
    for (int i = 0; i < d->ndefined; i++) {
        const Defined *v = &d->defined[i];
        if (!is_function(v) || (file && strcmp(v->file, file))) {
            continue;
        }
        int k = first_line(d, v->addr), line = k < d->nlines && d->lines[k].addr == v->addr ? d->lines[k].line : last;
        late[i] = v->in_header || line < last;
        last = !late[i] ? line : last;
    }
}

// Does the source give this global a value? -1 when it doesn't define it.
static int value_in_source(const Source_tree *s, const char *name)
{
    int depth = 0, value = 0, named = 0, found = -1, ours = 1;       // value: behind the "="; ours: not an `extern`
    for (int i = 0; i < s->ntok; i++) {
        char c = s->tok[i].len == 1 ? s->tok[i].p[0] : 0;
        if (!depth && c == '=') {
            value = 1;
            found = named && ours ? 1 : found;
        } else if (!depth && (c == ',' || c == ';')) {
            value = named = 0;
            ours = c == ',' ? ours : 1;
        } else if (!depth && is_token(s, i, "extern")) {
            ours = 0;
        } else if (!value && is_token(s, i, name)) {
            named = 1;
            found = found < 0 && ours ? 0 : found;
        }
        depth += c && strchr("([{", c) ? 1 : c && strchr(")]}", c) ? -1 : 0;
        if (!depth && c == '}' && !value) {                  // the end of a function or a type
            named = 0;
            ours = 1;
        }
    }
    return found;
}

// Is the variable at this address anything but zeros when the game starts?
static int is_nonzero(uint32_t addr)
{
    for (int i = 0; i < game.nvars; i++) {
        const uint8_t *b = game.vars[i].addr == addr ? game_bytes(addr, game.vars[i].size) : NULL;
        for (uint32_t k = 0; b && k < game.vars[i].size; k++) {
            if (b[k]) {
                return 1;
            }
        }
    }
    return 0;
}

// Does the original give it a value? -1 when its record can't tell.
static int value_in_original(const char *late, int i)
{
    const Defined *v = &game.debug.defined[i];
    const ElfSymbol *g;
    if (v->kind != 'G') {
        return v->kind != 'B';
    }
    int functions = 0;
    for (int k = 0; k < game.debug.ndefined; k++) {
        const Defined *f = &game.debug.defined[k];
        if (is_function(f) && !late[k] && !strcmp(f->file, v->file)) {
            if (k > i) {
                return 1;
            }
            functions++;
        }
    }
    return (g = game_global(v->name)) && is_nonzero(g->addr) ? 1 : functions ? 0 : -1;
}

// The one thing of this name in the file, or in the function; -1 when there is none, or more than one.
static int find_defined(const Debug *d, const char *file, const Defined *like)
{
    int found = -1;
    for (int i = 0; i < d->ndefined; i++) {
        const Defined *v = &d->defined[i];
        if (is_function(v) == is_function(like) && !strcmp(v->name, like->name) && (!file || !strcmp(v->file, file)) && !v->func == !like->func
            && (!v->func || !strcmp(v->func, like->func))) {
            if (found >= 0) {
                return -1;
            }
            found = i;
        }
    }
    return found;
}

// Is something wrong with its contents? Then that is reported elsewhere.
static int wrong_contents(const Unit *u, const Defined *v)
{
    char note[700];
    for (int i = 0; v->func && i < u->ndata; i++) {
        const Datum *d = &u->data[i];
        size_t n = d->func && !strcmp(d->func, v->func) ? inner_name(d->name) : 0;
        if (n && !strncmp(d->name, v->name, n) && !v->name[n]) {
            return wrong_static(u, d->name, note, sizeof note);
        }
    }
    return v->func || !elf_symbol(&u->real, v->name) || wrong_static(u, v->name, note, sizeof note);
}

static int by_from(const void *a, const void *b)
{
    return ((const Placed *) a)->from - ((const Placed *) b)->from;
}

// Print the variables that stand elsewhere in ours: as few as possible, and never a function, which `rules` reports.
static int show_moved(const Unit *u, Placed *p, int n)
{
    int count = 0, best = -1;
    int *weight = xalloc((size_t) (n + 1) * sizeof *weight), *before = xalloc((size_t) (n + 1) * sizeof *before);
    qsort(p, (size_t) n, sizeof *p, by_from);
    for (int i = 0; i < n; i++) {                            // the heaviest row that is in the same order in both
        before[i] = -1;
        for (int k = 0; k < i; k++) {
            if (p[k].to < p[i].to && weight[k] > (before[i] < 0 ? 0 : weight[before[i]])) {
                before[i] = k;
            }
        }
        weight[i] = (before[i] < 0 ? 0 : weight[before[i]]) + (is_function(p[i].mine) ? 1000 : 1);
        best = best < 0 || weight[i] > weight[best] ? i : best;
        p[i].moved = 1;
    }
    for (int i = best; i >= 0; i = before[i]) {
        p[i].moved = 0;
    }
    for (int i = 0; i < n; i++) {
        if (p[i].moved && !is_function(p[i].mine)) {
            const Defined *a = i ? p[i - 1].mine : NULL, *b = i + 1 < n ? p[i + 1].mine : NULL;
            printf("  ORDER   %-20s %s: in the original it stands ", u->unit, p[i].mine->name);
            if (a && b) {
                printf("between %s%s and %s%s\n", a->name, is_function(a) ? "()" : "", b->name, is_function(b) ? "()" : "");
            } else {
                printf(a ? "behind %s%s\n" : "before %s%s\n", (a ? a : b)->name, is_function(a ? a : b) ? "()" : "");
            }
            count++;
        }
    }
    free(weight);
    free(before);
    return count;
}

// Report the variables of a file that have a value in only one of the two, and those that are defined in another order.
static void check_values(const Unit *u, const char *text, int *values, int *places)
{
    const Debug *d = &u->debug;
    static char *late;                                       // of the original's functions
    char *ours_late = xalloc((size_t) d->ndefined + 1);
    Source_tree s = {0};
    Placed *row[2];                                          // functions and variables with a value; statics without one
    int n[2] = {0};
    if (!late) {
        late = xalloc((size_t) game.debug.ndefined + 1);
    }
    find_late(&game.debug, u->unit, late);
    find_late(d, NULL, ours_late);
    read_tokens(&s, text, 1, 1);
    for (int k = 0; k < 2; k++) {
        row[k] = xalloc((size_t) (d->ndefined + 1) * sizeof *row[k]);
    }
    for (int i = 0; i < d->ndefined; i++) {
        const Defined *v = &d->defined[i];
        int at = find_defined(d, NULL, v) == i ? find_defined(&game.debug, u->unit, v) : -1, list = 0;
        if (at < 0) {
            continue;
        }
        if (is_function(v)) {
            list = ours_late[i] || late[at] ? -1 : 0;
        } else {
            int mine = v->kind == 'G' ? value_in_source(&s, v->name) : v->kind != 'B', theirs = value_in_original(late, at);
            if (mine >= 0 && theirs >= 0 && mine != theirs && !wrong_contents(u, v)) {
                printf("  VALUE   %-20s %s%s%s%s: %s\n", u->unit, v->name, v->func ? " in " : "", v->func ? v->func : "", v->func ? "()" : "",
                       mine ? "has no initial value in the original, not even 0" : "has an initial value in the original: 0 or NULL");
                ++*values;
            }
            list = v->func || mine != theirs || (!mine && v->kind == 'G') ? -1 : mine ? 0 : 1;
        }
        if (list >= 0) {
            row[list][n[list]++] = (Placed) {v, &game.debug.defined[at], at, i, 0};
        }
    }
    for (int k = 0; k < 2; k++) {
        *places += show_moved(u, row[k], n[k]);
        free(row[k]);
    }
    free(ours_late);
    free(s.tok);
}

#endif
