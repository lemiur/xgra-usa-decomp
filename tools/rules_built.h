// rules_built.h -- what the compiler makes of a function, line by line, next to the original's instructions
//
// build/bin/match does the work; this runs it and reads its listing.

#ifndef HH_RULES_BUILT_H
#define HH_RULES_BUILT_H

#include "near_stabs.h"
#include <errno.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

enum { R_DIFFERS, R_SAME, R_ELSEWHERE };                     // R_ELSEWHERE: the same branch, to another place

typedef struct {
    int want, ours;                                          // offsets in the function, -1 for none
    int line;                                                // of our source
    int state;
    char text[41];                                           // our instruction
} Row;

typedef struct {
    char *unit, *name;
    int matches;                                             // the whole function
    Row *row;
    int nrow;
} Built;

typedef struct {
    Built *list;
    int n;
    const char *trouble;                                     // why there is nothing
} Build;

// Run match on some functions of the sources in `folder` and return what it printed.
static char *run_match(const char *folder, const char *const *name, int n)
{
    const char *tool = hh_shared("build/bin/match");
    const char **argv = xalloc((size_t) (n + 8) * sizeof *argv);
    int k = 0, to[2];
    argv[k++] = tool;
    argv[k++] = "-a";
    argv[k++] = "-j";
    argv[k++] = "4";
    argv[k++] = "-s";
    argv[k++] = folder;
    for (int i = 0; i < n; i++) {
        argv[k++] = name[i];
    }
    if (access(tool, X_OK)) {
        free(argv);
        return NULL;
    }
    fflush(stdout);
    if (pipe(to)) {
        die("pipe: %s", strerror(errno));
    }
    pid_t pid = fork();
    if (pid < 0) {
        die("fork: %s", strerror(errno));
    }
    if (!pid) {
        dup2(to[1], 1);
        dup2(to[1], 2);
        close(to[0]);
        close(to[1]);
        execv(tool, (char *const *) (uintptr_t) argv);
        _exit(127);
    }
    close(to[1]);
    size_t used = 0, room = 1 << 16;
    char *text = xalloc(room + 1);
    for (ssize_t got; (got = read(to[0], text + used, room - used)) > 0 || (got < 0 && errno == EINTR);) {
        used += got > 0 ? (size_t) got : 0;
        if (used == room) {
            room *= 2;
            text = realloc(text, room + 1);
            if (!text) {
                die("out of memory");
            }
        }
    }
    text[used] = 0;
    close(to[0]);
    waitpid(pid, NULL, 0);
    free(argv);
    return text;
}

static int hex_field(const char *p)                          // a right-aligned offset in 5 columns, or -1
{
    int v = -1;
    for (int i = 0; i < 5; i++) {
        if (isxdigit((unsigned char) p[i])) {
            v = (v < 0 ? 0 : v * 16) + (isdigit((unsigned char) p[i]) ? p[i] - '0' : tolower((unsigned char) p[i]) - 'a' + 10);
        } else if (p[i] != ' ' || v >= 0) {
            return -1;
        }
    }
    return v;
}

// "  MATCH   ai/ai_cmn.c   NAME" begins a function and "  ai/ai_cmn.c:12  source  (original line 9)" a source line. One of a header, from an inline function,
// is "  in math.h:12  source ...": its instructions belong to no line of the file, whatever the number.
// An instruction is "* OFFSET  ORIGINAL | OFFSET  OURS WHAT DIFFERS", in fixed columns, with the * when it differs.
static void read_listing(Build *b, char *text)
{
    enum { LEFT = 2, SIGN = 50, RIGHT = 52, OURS = 59, WHAT = 100 };
    Built *f = NULL;
    int line = -1;
    for (char *p = text, *next; *p; p = next) {
        size_t n = strcspn(p, "\n"), unit = f ? strlen(f->unit) : 0;
        char a[300], c[300];
        next = p + n + (p[n] == '\n');
        p[n] = 0;
        if (sscanf(p, "  MATCH %299s %299s", a, c) == 2 || sscanf(p, "  DIFFERS %299s %299s", a, c) == 2) {
            GROW(b->list, b->n);
            b->list[b->n++] = (Built) {strdup(a), strdup(c), p[2] == 'M', NULL, 0};
            f = &b->list[b->n - 1];
            line = -1;
        } else if (f && n > unit + 3 && !strncmp(p, "  ", 2) && !strncmp(p + 2, f->unit, unit) && p[2 + unit] == ':') {
            line = atoi(p + 3 + unit);
        } else if (f && line >= 0 && !strncmp(p, "  in ", 5)) {
            line = 0;
        } else if (f && line >= 0 && n >= OURS && strchr("|<>", p[SIGN]) && p[SIGN - 1] == ' ' && p[SIGN + 1] == ' ') {
            Row r = {hex_field(p + LEFT), hex_field(p + RIGHT), line, p[0] == ' ' ? R_SAME : R_DIFFERS, ""};
            if (n > WHAT && !strncmp(p + WHAT, "branch goes", 11)) {
                r.state = R_ELSEWHERE;
            }
            if (r.want >= 0 || r.ours >= 0) {
                size_t len = strnlen(p + OURS, 40);
                memcpy(r.text, p + OURS, len);
                while (len && r.text[len - 1] == ' ') {
                    r.text[--len] = 0;
                }
                GROW(f->row, f->nrow);
                f->row[f->nrow++] = r;
            }
        }
    }
}

static Build build_functions(const char *folder, const char *const *name, int n)
{
    Build b = {0};
    for (int i = 0; i < n; i += 50) {                        // match takes 60 names
        char *text = run_match(folder, name + i, n - i < 50 ? n - i : 50);
        if (!text) {
            b.trouble = "it can't be shown, because build/bin/match is missing (make -C tools)";
            return b;
        }
        read_listing(&b, text);
        free(text);
    }
    return b;
}

static const Built *find_built(const Build *b, const char *unit, const char *name)
{
    for (int i = 0; i < b->n; i++) {
        if (!strcmp(b->list[i].name, name) && !strcmp(b->list[i].unit, unit) && b->list[i].nrow) {
            return &b->list[i];
        }
    }
    return NULL;
}

static int same_code(const Built *a, const Built *b)         // did both give the same instructions?
{
    int i = 0, k = 0;
    for (;; i++, k++) {
        while (i < a->nrow && a->row[i].ours < 0) {
            i++;
        }
        while (k < b->nrow && b->row[k].ours < 0) {
            k++;
        }
        if (i == a->nrow || k == b->nrow) {
            return i == a->nrow && k == b->nrow;
        }
        if (strcmp(a->row[i].text, b->row[k].text)) {
            return 0;
        }
    }
}

static void free_build(Build *b)
{
    for (int i = 0; i < b->n; i++) {
        free(b->list[i].unit);
        free(b->list[i].name);
        free(b->list[i].row);
    }
    free(b->list);
    *b = (Build) {0};
}

#endif
