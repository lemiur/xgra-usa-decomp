// draft_shape.h -- puts assignments and increments back inside the expressions that used them, and tidies loops

#ifndef DRAFT_SHAPE_H
#define DRAFT_SHAPE_H

#include "draft_exec.h"

static void count(Node *n)
{
    if (!n || n->refs++) {
        return;
    }
    count(n->a);
    count(n->b);
    count(n->c);
    for (int i = 0; i < n->nargs; i++) {
        count(n->arg[i]);
    }
}

static void count_chain(St *s)
{
    for (; s; s = s->next) {
        if (s->kind != S_CALL) {
            count(s->e);
        } else {
            count(s->e->a);
            count(s->e->b);
            for (int i = 0; i < s->e->nargs; i++) {
                count(s->e->arg[i]);
            }
        }
        count(s->to);
        count_chain(s->init);
        count_chain(s->body);
        count_chain(s->other);
        count_chain(s->step);
    }
}

static void recount(St *s)
{
    for (int i = 0; i < n_all; i++) {
        all_nodes[i]->refs = 0;
    }
    count_chain(s);
}

// Replace `from` below *slot, once
static bool replace(Node **slot, Node *from, Node *to, int depth)
{
    Node *n = *slot;

    if (!n || depth > 60) {
        return false;
    }
    if (n == from) {
        *slot = to;
        return true;
    }
    if (n->op == N_ASSIGN && n->b == from) {
        return false;
    }
    if (replace(&n->a, from, to, depth + 1) || replace(&n->b, from, to, depth + 1) || replace(&n->c, from, to, depth + 1)) {
        return true;
    }
    for (int i = 0; i < n->nargs; i++) {
        if (replace(&n->arg[i], from, to, depth + 1)) {
            return true;
        }
    }
    return false;
}

static bool replace_in(St *s, Node *from, Node *to)
{
    if (s->kind == S_CALL) {
        Node *n = s->e;
        if (replace(&n->a, from, to, 0) || replace(&n->b, from, to, 0)) {
            return true;
        }
        for (int i = 0; i < n->nargs; i++) {
            if (replace(&n->arg[i], from, to, 0)) {
                return true;
            }
        }
        return false;
    }
    if (s->kind != S_STORE && s->kind != S_COPY && s->kind != S_IF && s->kind != S_SWITCH && s->kind != S_RETURN) {
        return false;
    }
    return replace(&s->e, from, to, 0) || replace(&s->to, from, to, 0);
}

static Node *step_of(St *s, i64 *k)
{
    Node *v = s->e;

    if (v->op == N_EXT) {
        v = v->a;
    }
    if (v->op == N_ADD && is_const(v->b) && v->a->op == N_LOAD && same(v->a->a, s->to)) {
        *k = v->b->k;
        return v->a;
    }
    return NULL;
}

// One statement whose value or old value is used again.  -> true when it went into the other one
static bool embed(St *s, St *prev, St *rest, Node **last)
{
    Node *old, *w;
    i64 k;
    int far = 0;

    if (s->kind != S_STORE) {
        return false;
    }
    Node *v = s->e;
    while (v->op == N_ASSIGN) {                            // a = b = c = v
        v = v->b;
    }
    if (v != s->e && v->refs > 1 && rest && rest->kind == S_STORE && rest->e == v && (v->op == N_FCONST || (rest->base && rest->base->pc < s->addr))) {
        w = node(N_ASSIGN, s->to, s->e);
        w->size = s->size;
        w->flt = s->flt;
        rest->e = w;
        return true;
    }
    if (s->e->refs > 1 && s->e->op != N_PARAM) {
        w = node(N_ASSIGN, s->to, s->e);
        w->size = s->size;
        w->flt = s->flt;
        for (St *r = rest; r && far < 12; r = r->next, far++) {
            if (replace_in(r, s->e, w)) {
                return true;
            }
        }
        if (last && replace(last, s->e, w, 0)) {
            return true;
        }
    }
    old = step_of(s, &k);
    if (old && old->refs > 1) {
        bool found = (prev && (below(prev->e, old, 0) || below(prev->to, old, 0))) || (last && below(*last, old, 0));
        for (St *r = rest; r && far < 12 && !found; r = r->next, far++) {
            found = below(r->e, old, 0) || below(r->to, old, 0);
        }
        if (found) {
            Node copy = *old;
            Node *addr = s->to;
            if (old->refs > 2) {
                problem("a value used again after ++");
            }
            s->e = NULL;
            *old = copy;
            old->op = N_POST;
            old->a = addr;
            old->k = k;
            old->base = NULL;
            return true;
        }
    }
    return false;
}

static u32 first_pc(const Node *n)                          // of the loads in an address
{
    u32 best = 0xFFFFFFFF, x;

    if (!n) {
        return best;
    }
    if (n->op == N_LOAD) {
        best = n->pc;
    }
    x = first_pc(n->a);
    best = x < best ? x : best;
    x = n->op == N_LOAD ? best : first_pc(n->b);
    return x < best ? x : best;
}

// i = j = 0: two locals set on one line, the later declared one first
static bool one_line(const St *s, const St *next)
{
    Node *a = s->to, *b = next->to;

    if (a->op != N_FRAME || b->op != N_FRAME || !s->line || s->line != next->line || s->size != next->size || s->flt != next->flt) {
        return false;
    }
    for (u32 pc = s->addr + 4; pc <= next->addr; pc += 4) {
        if (note_at(fn->file, pc) >= 0) {
            return false;
        }
    }
    Local *x = slot_owner(a->k, s->addr), *y = slot_owner(b->k, next->addr);
    return x && y && x >= fn->l && x < fn->l + fn->nl && y >= fn->l && y < fn->l + fn->nl && y->order < x->order;
}

// x->a = x->b = 0: all the addresses are computed before the first store
static bool chained(St *s, St *next)
{
    Node *w, *v = s->kind == S_STORE ? s->e : NULL;

    while (v && v->op == N_ASSIGN) {
        v = v->b;
    }
    if (!next || s->kind != S_STORE || next->kind != S_STORE || !v || next->addr <= s->addr || (first_pc(next->to) >= s->addr && !one_line(s, next) && !(next->e == v && next->to->op == N_FRAME) && !(next->base && next->base->pc < s->addr))) {
        return false;
    }
    if (v->op == N_F2I && next->e->op == N_ASSIGN && next->e->b->op == N_LOAD && same(next->e->a, s->to) && same(next->e->b->a, s->to)) {
        next->e->b = s->e;                                 // a = b = (int) x: b is written, read and written again
        return true;
    }
    if (next->e->op == N_LOAD && same(next->e->a, s->to) && next->e->size == s->size) {
        // a = b = v, where b is read again
    } else if (next->e == v && v->op != N_LOAD && v->op != N_PARAM && v->op != N_CALL) {
        // a = b = x + y, still in its register
    } else if (v->op != N_CONST || next->e->op != N_CONST || v->k != next->e->k) {
        return false;
    }
    if (s->e->op == N_ASSIGN && same(s->e->a, s->to)) {    // written twice
        next->e = s->e;
        return true;
    }
    w = node(N_ASSIGN, s->to, s->e);
    w->size = s->size;
    w->flt = s->flt;
    next->e = w;
    return true;
}

// a = b = c for structures
static bool copied_on(St *s, St *next)
{
    Node *w;

    if (!next || s->kind != S_COPY || next->kind != S_COPY || s->size != next->size || !same(next->e, s->to) || next->to->op == N_FRAME || next->to->op == N_ADDR) {
        return false;
    }
    if (first_seq(next->to) >= first_seq(s->to)) {
        return false;
    }
    w = node(N_ASSIGN, s->to, s->e);
    w->size = 0;
    w->k = s->size;
    next->e = w;
    return true;
}

static St *shape(St *s, Node **last);

static St *shape(St *s, Node **last)
{
    St *first = NULL, **tail = &first, *prev = NULL;

    while (s) {
        St *next = s->next;

        if (s->kind == S_CALL && s->e->refs > 0) {         // its value is used by another statement
            s = next;
            continue;
        }
        if (embed(s, prev, next, last) || chained(s, next) || copied_on(s, next)) {
            s = next;
            continue;
        }
        if (s->init) {
            s->init = shape(s->init, &s->e);
        }
        s->body = shape(s->body, s->kind == S_DO ? &s->e : NULL);
        s->other = shape(s->other, NULL);
        s->step = shape(s->step, NULL);
        *tail = s;
        tail = &s->next;
        prev = s;
        s = next;
    }
    *tail = NULL;
    return first;
}

static bool has_continue(const St *s)
{
    for (; s; s = s->next) {
        if (s->kind == S_CONTINUE) {
            return true;
        }
        if (s->kind == S_WHILE || s->kind == S_FOR || s->kind == S_DO) {
            continue;
        }
        if (has_continue(s->body) || has_continue(s->other)) {
            return true;
        }
    }
    return false;
}

static St *make_break(St *loop)                            // while (1) { x = f(); if (!x) break; ... }
{
    St *i = NEW(St), *b = NEW(St), **tail;

    St *f = loop->init;                                    // while ((x = f()) != NULL): it is all on one line
    Node *c = loop->e;
    if (f && !f->next && f->kind == S_STORE && c && (c->op == N_EQ || c->op == N_NE) && is_const(c->b) && c->a->op == N_LOAD && same(c->a->a, f->to) && c->a->size == f->size) {
        Node *w = node(N_ASSIGN, f->to, f->e), *n = node(c->op, NULL, NULL);
        *n = *c;
        w->size = f->size;
        w->flt = f->flt;
        n->a = w;
        loop->e = n;
        loop->init = NULL;
        return loop;
    }
    b->kind = S_BREAK;
    i->kind = S_IF;
    i->line = loop->line;
    i->e = negate(loop->e);
    i->body = b;
    for (tail = &loop->init; *tail; tail = &(*tail)->next) {
    }
    *tail = i;
    i->next = loop->body;
    loop->body = loop->init;
    loop->init = NULL;
    loop->e = NULL;
    return loop;
}

static St *loops(St *s)
{
    St *first = NULL, **tail = &first, *prev = NULL, **prev_at = NULL;

    while (s) {
        St *next = s->next;

        s->body = loops(s->body);
        s->other = loops(s->other);
        if (s->kind == S_IF && !s->body && !s->other && next && next->kind == S_RETURN && !next->e) {
            St *r = NEW(St);                               // both ways lead out
            r->kind = S_RETURN;
            r->line = s->line;
            s->body = r;
        }
        if (s->kind == S_IF && s->text) {                  // a switch with a single case
            Node *c = s->e;
            bool plain = c->a && (c->a->op == N_LOAD || !is_k(c->b, 0));
            if (eq(s->text, "case") && c->op == N_EQ && is_const(c->b) && !s->other && plain) {
                St *k = NEW(St);
                k->kind = S_CASE;
                k->labels = NEW(CaseValue);
                k->labels[0].value = c->b->k;
                k->nlabels = 1;
                k->body = s->body;
                s->kind = S_SWITCH;
                s->e = c->a;
                s->body = k;
                s->text = NULL;
            } else if (eq(s->text, "case") && !s->other) { // if (x) { } else { ... }
                s->e = negate(s->e);
                s->other = s->body;
                s->body = NULL;
            } else if (eq(s->text, "case")) {
                s->text = NULL;
            }
        }
        if ((s->kind == S_WHILE || s->kind == S_FOR) && s->init) {
            if (s->kind == S_FOR && has_continue(s->body)) {
                problem("a loop condition with a statement in it");
            }
            make_break(s);
        }
        if (s->kind == S_WHILE && s->e && prev && prev->kind == S_STORE && prev->line == s->line && s->body && !has_continue(s->body)) {
            St **q = &s->body;                             // for (...) on one line
            while ((*q)->next) {
                q = &(*q)->next;
            }
            if ((*q)->kind == S_STORE && (*q)->line == s->line && same((*q)->to, prev->to)) {
                s->kind = S_FOR;
                s->step = *q;
                *q = NULL;
            }
        }
        if (s->kind == S_FOR && prev && prev->kind == S_STORE && prev_at && (prev->line == s->line || (!s->e && s->step && prev->line == s->step->line))) {
            s->init = prev;
            prev->next = NULL;
            tail = prev_at;
            prev = NULL;
        }
        *tail = s;
        prev_at = tail;
        prev = s;
        tail = &s->next;
        s = next;
    }
    *tail = NULL;
    return first;
}

#endif
