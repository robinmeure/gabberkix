/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Presethead */
/* The step sequencer's patterns and playhead (see seq.h). */
#include "seq.h"

static int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

static void var_blank(seq_var_t *v)
{
    unsigned i;
    for (i = 0; i < SEQ_TRACKS; i++)
        v->on[i] = 0;
    v->acc = 0;
    v->last = SEQ_STEPS;
    v->pad = 0;
    for (i = 0; i < SEQ_STEPS; i++)
        v->tune[i] = v->lvl[i] = 0;
}

static void pattern_factory(seq_pat_t *p, int first)
{
    unsigned v;
    for (v = 0; v < SEQ_VARS; v++)
        var_blank(&p->var[v]);
    p->shuffle = 0;
    p->accent = 6;
    p->chain = 0;
    p->pad = 0;
    if (first)
        p->var[0].on[0] = 0x1111u;
}

void seq_init(seq_t *s)
{
    unsigned p;
    s->d.magic = SEQ_MAGIC;
    s->d.version = SEQ_VERSION;
    s->d.pat_size = (uint16_t)sizeof(seq_pat_t);
    for (p = 0; p < SEQ_PATS; p++) {
        seq_pat_t *q = &s->d.pat[p];
        pattern_factory(q, p == 0);
    }
    s->sel_pat = s->sel_var = 0;
    s->pos = SEQ_NONE;
    s->cur_pat = s->cur_var = s->loops = 0;
}

int seq_valid(seq_t *s)
{
    unsigned p, v, i;
    if (s->d.magic != SEQ_MAGIC || s->d.version != SEQ_VERSION || s->d.pat_size != sizeof(seq_pat_t))
        return 0;
    for (p = 0; p < SEQ_PATS; p++) {
        seq_pat_t *q = &s->d.pat[p];
        for (v = 0; v < SEQ_VARS; v++) {
            seq_var_t *x = &q->var[v];
            x->last = (uint8_t)(x->last < 1u || x->last > SEQ_STEPS ? SEQ_STEPS : x->last);
            for (i = 0; i < SEQ_STEPS; i++) {
                x->tune[i] = (int8_t)clampi(x->tune[i], -SEQ_TUNE_MAX, SEQ_TUNE_MAX);
                x->lvl[i] = (int8_t)clampi(x->lvl[i], SEQ_LVL_MIN, 0);
            }
        }
        q->shuffle = (uint8_t)(q->shuffle > SEQ_SHUF_MAX ? SEQ_SHUF_MAX : q->shuffle);
        q->accent = (uint8_t)(q->accent > SEQ_ACC_MAX ? SEQ_ACC_MAX : q->accent);
        q->chain = (uint8_t)(q->chain != 0);
    }
    s->sel_pat = s->sel_var = 0;
    s->pos = SEQ_NONE;
    s->cur_pat = s->cur_var = s->loops = 0;
    return 1;
}

/* ---- audio */
void seq_start(seq_t *s) { s->pos = SEQ_NONE; }

void seq_step(seq_t *s, seq_hit_t *h)
{
    const seq_pat_t *p;
    const seq_var_t *v;
    unsigned st = 0, t;
    int take = 1;                        /* the start, or the loop's end: what is chosen is taken */
    if (s->pos != SEQ_NONE) {
        st = (unsigned)s->pos + 1u;
        if (st < s->d.pat[s->cur_pat].var[s->cur_var].last)
            take = 0;
        else
            st = 0;
    }
    if (take) {
        uint8_t pat = s->sel_pat;
        s->loops = (uint8_t)(s->pos == SEQ_NONE || pat != s->cur_pat ? 0u : s->loops + 1u);
        s->cur_pat = pat;
        s->cur_var = s->d.pat[pat].chain ? (uint8_t)(s->loops & 1u) : s->sel_var;
    }
    s->pos = (uint8_t)st;
    p = &s->d.pat[s->cur_pat];
    v = &p->var[s->cur_var];
    h->step = (uint8_t)st;
    h->tracks = 0;
    for (t = 0; t < SEQ_TRACKS; t++)
        if (v->on[t] >> st & 1u)
            h->tracks |= (uint16_t)(1u << t);
    h->accent = (uint8_t)(v->acc >> st & 1u);
    h->semis = v->tune[st];
    h->db = (int8_t)(v->lvl[st] + (h->accent ? p->accent : 0));
    h->acc_db = (int8_t)(h->accent ? p->accent : 0);
    h->shuf = st & 1u ? p->shuffle : 0;
}

void seq_skip(seq_t *s, unsigned steps)
{
    seq_hit_t h;
    while (steps) {
        if (s->pos == SEQ_NONE) {
            seq_step(s, &h);
            steps--;
            continue;
        }
        /* Once the selected pattern is current, whole A/B pairs can be skipped. */
        if (s->cur_pat == s->sel_pat && s->pos == 0u) {
            seq_pat_t *p = &s->d.pat[s->cur_pat];
            if ((p->chain && s->cur_var == (s->loops & 1u)) ||
                (!p->chain && s->cur_var == s->sel_var)) {
                unsigned span = p->var[s->cur_var].last;
                unsigned loops = 1;
                unsigned whole;
                if (p->chain) {
                    span += p->var[s->cur_var ^ 1u].last;
                    loops = 2;
                }
                whole = steps / span;
                if (whole) {
                    s->loops = (uint8_t)(s->loops + whole * loops);
                    steps %= span;
                    if (!steps)
                        return;
                }
            }
        }
        seq_step(s, &h);
        steps--;
    }
}

/* ---- the main loop */
seq_pat_t *seq_pattern(seq_t *s) { return &s->d.pat[s->sel_pat]; }
seq_var_t *seq_edit(seq_t *s) { return &s->d.pat[s->sel_pat].var[s->sel_var]; }

void seq_select(seq_t *s, int pat, int var)
{
    s->sel_pat = (uint8_t)clampi(pat, 0, SEQ_PATS - 1);
    s->sel_var = (uint8_t)clampi(var, 0, SEQ_VARS - 1);
}

void seq_toggle(seq_t *s, unsigned track, unsigned step)
{
    if (track < SEQ_TRACKS && step < SEQ_STEPS)
        seq_edit(s)->on[track] ^= (uint16_t)(1u << step);
}

int seq_tune(seq_t *s, unsigned step, int d)
{
    seq_var_t *v = seq_edit(s);
    if (step >= SEQ_STEPS)
        return 0;
    v->tune[step] = (int8_t)clampi(v->tune[step] + d, -SEQ_TUNE_MAX, SEQ_TUNE_MAX);
    return v->tune[step];
}

int seq_level(seq_t *s, unsigned step, int d)
{
    seq_var_t *v = seq_edit(s);
    if (step >= SEQ_STEPS)
        return 0;
    v->lvl[step] = (int8_t)clampi(v->lvl[step] + d, SEQ_LVL_MIN, 0);
    return v->lvl[step];
}

void seq_accent(seq_t *s, unsigned step, int on)
{
    seq_var_t *v = seq_edit(s);
    if (step >= SEQ_STEPS)
        return;
    if (on)
        v->acc |= (uint16_t)(1u << step);
    else
        v->acc &= (uint16_t)~(1u << step);
}

int seq_last(seq_t *s, int d)
{
    seq_var_t *v = seq_edit(s);
    v->last = (uint8_t)clampi((int)v->last + d, 1, SEQ_STEPS);
    return v->last;
}

int seq_shuffle(seq_t *s, int d)
{
    seq_pat_t *p = seq_pattern(s);
    p->shuffle = (uint8_t)clampi((int)p->shuffle + d, 0, SEQ_SHUF_MAX);
    return p->shuffle;
}

int seq_accent_db(seq_t *s, int d)
{
    seq_pat_t *p = seq_pattern(s);
    p->accent = (uint8_t)clampi((int)p->accent + d, 0, SEQ_ACC_MAX);
    return p->accent;
}

int seq_chain(seq_t *s, int on)
{
    seq_pat_t *p = seq_pattern(s);
    p->chain = (uint8_t)(on < 0 ? !p->chain : on != 0);
    return p->chain;
}

void seq_clear(seq_t *s) { var_blank(seq_edit(s)); }

void seq_copy(seq_t *s)
{
    seq_pat_t *p = seq_pattern(s);
    p->var[s->sel_var ^ 1u] = p->var[s->sel_var];
}

void seq_copy_pattern(seq_pat_t *destination, const seq_pat_t *source)
{
    *destination = *source;
}

void seq_duplicate(seq_t *s, unsigned source, unsigned destination)
{
    if (source < SEQ_PATS && destination < SEQ_PATS && source != destination)
        seq_copy_pattern(&s->d.pat[destination], &s->d.pat[source]);
}

void seq_restore_factory(seq_t *s, unsigned pattern)
{
    if (pattern < SEQ_PATS)
        pattern_factory(&s->d.pat[pattern], pattern == 0);
}
