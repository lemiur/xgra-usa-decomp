// match_source.h -- which statement of our source is on a line: a small reader for the body of one function
//
// It knows the shape of statements, not their meaning, and expects the project's layout only in that a statement starts
// on a line of its own.

#ifndef MATCH_SOURCE_H
#define MATCH_SOURCE_H

#include <ctype.h>

#include "match_game.h"

typedef struct {
    const char *p;
    int len, line;
} Token;

enum { S_BLOCK, S_IF, S_FOR, S_WHILE, S_DO, S_SWITCH, S_EXPR, S_DECL, S_RETURN, S_BREAK, S_CONTINUE, S_GOTO, S_EMPTY };

typedef struct {
    int kind;
    int parent;                                              // -1: none
    int arm;                                                 // of an if: 1 what follows it, 2 its else
    int line, end;                                           // of a block its braces, of if/for/while/switch the head only
    int else_line;                                           // of an if, 0 without one
    int nstmt, ndecl;                                        // in a block
    int first;                                               // the first thing in its block, or only declarations before it
    int init;                                                // a declaration with a value
    int endless, step;                                       // of a loop: no condition; a for with a third part
    int from, to;                                            // its tokens
} Node;

typedef struct {
    Token *tok;
    int ntok;
    Node *node;
    int nnode;
    int at;
} Source_tree;

static int is_token(const Source_tree *s, int i, const char *text)
{
    return i < s->ntok && (int) strlen(text) == s->tok[i].len && !memcmp(s->tok[i].p, text, (size_t) s->tok[i].len);
}

static int is_word(const Source_tree *s, int i)
{
    return i < s->ntok && (isalpha((unsigned char) s->tok[i].p[0]) || s->tok[i].p[0] == '_');
}

// The tokens of a body, from its "{" to the "}" that closes it, or with `whole` those of a file. 0 when it isn't closed.
static int read_tokens(Source_tree *s, const char *p, int line, int whole)
{
    int depth = 0, bol = whole;
    while (*p) {
        const char *start = p;
        if (*p == '\n') {
            line++;
            p++;
            bol = 1;
            continue;
        }
        if (isspace((unsigned char) *p)) {
            p++;
            continue;
        }
        if (*p == '#' && bol) {                              // a directive, with its continued lines
            for (; *p && *p != '\n'; p++) {
                if (*p == '\\' && p[1] == '\n') {
                    p++;
                    line++;
                }
            }
            continue;
        }
        bol = 0;
        if (p[0] == '/' && p[1] == '/') {
            p += strcspn(p, "\n");
            continue;
        }
        if (p[0] == '/' && p[1] == '*') {
            for (p += 2; *p && !(p[0] == '*' && p[1] == '/'); p++) {
                line += *p == '\n';
            }
            p += *p ? 2 : 0;
            continue;
        }
        if (*p == '"' || *p == '\'') {
            char quote = *p++;
            while (*p && *p != quote && *p != '\n') {
                uint8_t c = (uint8_t) *p;
                p += (*p == '\\' || (c >= 0x81 && c <= 0x9F) || (c >= 0xE0 && c <= 0xFC)) && p[1] ? 2 : 1;       // Shift-JIS
            }
            p += *p == quote;
        } else if (isalnum((unsigned char) *p) || *p == '_') {
            while (isalnum((unsigned char) *p) || *p == '_' || (*p == '.' && isdigit((unsigned char) *start))) {
                p++;
            }
        } else if (!strncmp(p, "...", 3)) {
            p += 3;
        } else if (p[1] == '=' && strchr("=!<>+-*/%&|^", *p)) {
            p += 2;
        } else if (p[0] == p[1] && strchr("&|+-<>", *p)) {
            p += 2;
        } else {
            p++;
        }
        s->tok = grow(s->tok, s->ntok, sizeof *s->tok);
        s->tok[s->ntok++] = (Token) {start, (int) (p - start), line};
        depth += *start == '{' ? 1 : *start == '}' ? -1 : 0;
        if (!depth && !whole) {
            return 1;
        }
    }
    return whole;
}

static int new_node(Source_tree *s, int kind, int parent, int arm)
{
    s->node = grow(s->node, s->nnode, sizeof *s->node);
    s->node[s->nnode] = (Node) {.kind = kind, .parent = parent, .arm = arm, .line = s->tok[s->at].line, .end = s->tok[s->at].line, .from = s->at, .to = s->at};
    if (parent >= 0 && s->node[parent].kind == S_BLOCK) {
        Node *b = &s->node[parent];
        s->node[s->nnode].first = b->nstmt == 0;
        *(kind == S_DECL ? &b->ndecl : &b->nstmt) += 1;
    }
    return s->nnode++;
}

// Move past what is in brackets; s->at is on the opening one. Returns the place of the closing one.
static int skip_brackets(Source_tree *s)
{
    int depth = 0;
    for (; s->at < s->ntok; s->at++) {
        char c = s->tok[s->at].p[0];
        depth += strchr("([{", c) ? 1 : strchr(")]}", c) ? -1 : 0;
        if (!depth) {
            return s->at++;
        }
    }
    return s->ntok - 1;
}

static int starts_declaration(const Source_tree *s, int i)
{
    static const char *const words[] = {"static", "extern", "const", "volatile", "register", "struct", "union", "enum", "unsigned", "signed", "int",
                                        "char", "short", "long", "float", "double", "void", "auto"};
    for (size_t k = 0; k < sizeof words / sizeof *words; k++) {
        if (is_token(s, i, words[k])) {
            return 1;
        }
    }
    if (!is_word(s, i)) {
        return 0;
    }
    int stars = 0;
    for (i++; is_token(s, i, "*"); i++) {
        stars++;
    }
    return is_word(s, i) && (!stars || is_token(s, i + 1, ";") || is_token(s, i + 1, "=") || is_token(s, i + 1, "[") || is_token(s, i + 1, ","));
}

static void read_statement(Source_tree *s, int parent, int arm)
{
    static const struct {
        const char *word;
        int kind;
    } words[] = {{"if", S_IF}, {"for", S_FOR}, {"while", S_WHILE}, {"switch", S_SWITCH}, {"do", S_DO}, {"return", S_RETURN}, {"break", S_BREAK},
                 {"continue", S_CONTINUE}, {"goto", S_GOTO}, {";", S_EMPTY}, {"{", S_BLOCK}};
    for (;;) {                                               // labels
        int i = s->at;
        if (is_token(s, i, "case") || is_token(s, i, "default")) {
            while (s->at < s->ntok && !is_token(s, s->at, ":")) {
                s->at++;
            }
            s->at++;
        } else if (is_word(s, i) && is_token(s, i + 1, ":")) {
            s->at += 2;
        } else {
            break;
        }
        if (is_token(s, s->at, "}")) {
            return;
        }
    }
    if (s->at >= s->ntok) {
        return;
    }
    int kind = -1;
    for (size_t k = 0; k < sizeof words / sizeof *words; k++) {
        if (is_token(s, s->at, words[k].word)) {
            kind = words[k].kind;
        }
    }
    kind = kind >= 0 ? kind : starts_declaration(s, s->at) ? S_DECL : S_EXPR;
    int n = new_node(s, kind, parent, arm);
    if (kind == S_BLOCK) {
        s->at++;
        while (s->at < s->ntok && !is_token(s, s->at, "}")) {
            read_statement(s, n, 0);
        }
        s->node[n].end = s->tok[s->at < s->ntok ? s->at : s->ntok - 1].line;
        s->node[n].to = s->at++;
    } else if (kind == S_IF || kind == S_FOR || kind == S_WHILE || kind == S_SWITCH) {
        s->at++;
        int open = s->at, close = skip_brackets(s), part = 0;
        s->node[n].end = s->tok[close].line;
        s->node[n].to = close;
        s->node[n].endless = kind == S_WHILE && close == open + 2 && s->tok[open + 1].p[0] == '1';
        for (int i = open + 1, depth = 0; kind == S_FOR && i < close; i++) {
            char c = s->tok[i].p[0];
            depth += strchr("([{", c) ? 1 : strchr(")]}", c) ? -1 : 0;
            if (c == ';' && !depth) {
                part++;
                s->node[n].endless |= part == 2 && is_token(s, i - 1, ";");
            } else if (part == 2) {
                s->node[n].step = 1;
            }
        }
        read_statement(s, n, 1);
        if (kind == S_IF && is_token(s, s->at, "else")) {
            s->node[n].else_line = s->tok[s->at++].line;
            read_statement(s, n, 2);
        }
    } else if (kind == S_DO) {
        s->at++;
        read_statement(s, n, 1);
        if (is_token(s, s->at, "while")) {
            s->at++;
            s->node[n].line = s->tok[s->at].line;            // it is noted at its end
            s->node[n].end = s->tok[skip_brackets(s)].line;
            s->at++;
        }
    } else {
        int depth = 0;
        for (; s->at < s->ntok; s->at++) {
            char c = s->tok[s->at].p[0];
            depth += strchr("([{", c) ? 1 : strchr(")]}", c) ? -1 : 0;
            if (depth < 0) {
                return;                                      // a ";" is missing
            }
            if (!depth && c == ';') {
                break;
            }
            s->node[n].init |= !depth && kind == S_DECL && is_token(s, s->at, "=");
        }
        s->node[n].to = s->at;
        s->node[n].end = s->tok[s->at < s->ntok ? s->at : s->ntok - 1].line;
        s->at++;
    }
}

// Read the body whose "{" is on that line, when it is the function's. NULL when it isn't.
static Source_tree *source_tree(const char *text, const char *func, int line)
{
    const char *p = text, *head = text;                      // head: ten lines above it, for a long list of parameters
    int found = 0;
    for (int n = 1; p && n < line; n++) {
        p = strchr(p, '\n');
        p = p ? p + 1 : NULL;
        if (n > 10) {
            head = strchr(head, '\n') + 1;
        }
    }
    if (!p || p[strspn(p, " \t")] != '{') {
        return NULL;
    }
    for (const char *q = head; (q = strstr(q, func)) && q < p; q++) {
        found |= q[strlen(func)] == '(' && (q == text || (!isalnum((unsigned char) q[-1]) && q[-1] != '_'));
    }
    Source_tree *s = xalloc(sizeof *s);
    if (!found || !read_tokens(s, p + strspn(p, " \t"), line, 0)) {
        return NULL;
    }
    read_statement(s, -1, 0);
    return s;
}

// The statement that a line belongs to, or -1: a brace, an else.
static int node_at(const Source_tree *s, int line)
{
    int best = -1;
    for (int i = 0; i < s->nnode; i++) {
        const Node *n = &s->node[i];
        if (n->kind != S_BLOCK && n->line <= line && line <= n->end) {
            best = i;
        }
    }
    return best;
}

static int else_at(const Source_tree *s, int line)
{
    for (int i = 0; i < s->nnode; i++) {
        if (s->node[i].kind == S_IF && s->node[i].else_line == line) {
            return i;
        }
    }
    return -1;
}

static int is_inside(const Source_tree *s, int n, int outer)
{
    while (n >= 0 && n != outer) {
        n = s->node[n].parent;
    }
    return n >= 0;
}

// The variable that a statement gives a value: `x = ...` or `int x = ...`. Its token, or -1.
static int assigned(const Source_tree *s, int n)
{
    if (n < 0) {
        return -1;
    }
    const Node *d = &s->node[n];
    if (d->kind == S_EXPR) {
        return is_word(s, d->from) && is_token(s, d->from + 1, "=") ? d->from : -1;
    }
    if (d->kind == S_DECL) {
        for (int i = d->from + 1; i <= d->to; i++) {
            if (is_token(s, i, "=")) {
                int k = i - 1;
                while (k > d->from && !is_word(s, k)) {      // int x[2] = ...
                    k--;
                }
                return k;
            }
        }
    }
    return -1;
}

// The names declared by a declaration, one call for each: start with *i = the node's first token.
static int declared(const Source_tree *s, int n, int *i)
{
    int depth = 0;
    for (; *i <= s->node[n].to; (*i)++) {
        char c = s->tok[*i].p[0];
        if (!depth && is_word(s, *i) && *i > s->node[n].from) {
            char next = s->tok[*i + 1].p[0];
            if (strchr(";,=[", next) && s->tok[*i + 1].len == 1) {
                int found = *i;
                for (int d = 0; *i <= s->node[n].to; (*i)++) {        // its size and value
                    char e = s->tok[*i].p[0];
                    d += strchr("([{", e) ? 1 : strchr(")]}", e) ? -1 : 0;
                    if (!d && (e == ',' || e == ';')) {
                        break;
                    }
                }
                (*i)++;
                return found;
            }
        }
        depth += strchr("([{", c) ? 1 : strchr(")]}", c) ? -1 : 0;
    }
    return -1;
}

// The text of a statement on one line, shortened.
static const char *node_text(const Source_tree *s, int n)
{
    static char text[4][64];
    static int turn;
    char *out = text[turn++ & 3];
    size_t at = 0;
    const char *p = s->tok[s->node[n].from].p, *end = s->tok[s->node[n].to].p + (s->node[n].kind <= S_SWITCH);
    for (; p < end && at < 44; p++) {
        if (isspace((unsigned char) *p)) {
            at += at && out[at - 1] != ' ' ? (size_t) (out[at] = ' ', 1) : 0;
        } else {
            out[at++] = *p & 0x80 ? '?' : *p;
        }
    }
    snprintf(out + at, sizeof text[0] - at, p < end ? "..." : "");
    return out;
}

#endif
