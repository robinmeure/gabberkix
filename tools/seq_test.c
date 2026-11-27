/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Presethead */
/* The step sequencer's checks (app/seq/seq.c), on the host: the steps in order and the loop's end, the last step, a
 * pattern or variation chosen taken at the end of the loop only, chaining, a step's pitch, level and accent in what it
 * hands the sound, the shuffle on the odd steps only, copy and clear, and a store that is not loaded as it is.
 * Build and run: tools/build_render.sh, then build/seq_test (exit 1 on a failure). */
#include <stdio.h>
#include <string.h>
#include "seq.h"

static int fails;
#define CHECK(c)                                                                                                       \
    do {                                                                                                               \
        if (!(c)) {                                                                                                    \
            printf("FAIL line %d: %s\n", __LINE__, #c);                                                                \
            fails++;                                                                                                   \
        }                                                                                                              \
    } while (0)

static seq_hit_t step(seq_t *s)
{
    seq_hit_t h;
    seq_step(s, &h);
    return h;
}

static void steps(seq_t *s, int n)       /* n steps on, their hits dropped */
{
    while (n-- > 0)
        step(s);
}

int main(void)
{
    static seq_t s;
    static seq_t fast;
    seq_hit_t h, h2;
    int i;

    /* a new sequencer: 1A is a kick on every beat, the rest empty */
    seq_init(&s);
    CHECK(seq_valid(&s));
    CHECK(s.d.pat[0].var[0].on[0] == 0x1111);
    CHECK(s.d.pat[0].var[1].on[0] == 0 && s.d.pat[1].var[0].on[0] == 0);
    seq_init(&s);
    seq_start(&s);
    for (i = 0; i < 40; i++) {           /* the steps in order, through the loop's end twice */
        h = step(&s);
        CHECK(h.step == i % 16);
        CHECK((h.tracks & 1) == (i % 4 == 0));
        CHECK(!(h.tracks & ~1));
    }

    /* the last step: a loop of 5 */
    seq_init(&s);
    seq_select(&s, 0, 0);
    seq_last(&s, -11);
    CHECK(seq_edit(&s)->last == 5);
    seq_start(&s);
    for (i = 0; i < 12; i++)
        CHECK(step(&s).step == i % 5);
    CHECK(seq_last(&s, -10) == 1 && seq_last(&s, 100) == 16);

    /* a pitch, a level and an accent in the hit; the shuffle on the odd steps only */
    seq_init(&s);
    seq_toggle(&s, 0, 1);
    CHECK(seq_edit(&s)->on[0] == 0x1113);
    CHECK(seq_tune(&s, 1, 3) == 3 && seq_tune(&s, 1, 100) == SEQ_TUNE_MAX && seq_tune(&s, 1, -100) == -SEQ_TUNE_MAX);
    seq_tune(&s, 1, 15);
    CHECK(seq_level(&s, 4, -6) == -6 && seq_level(&s, 4, 100) == 0 && seq_level(&s, 4, -100) == SEQ_LVL_MIN);
    seq_level(&s, 4, 12);                /* -6 */
    seq_accent(&s, 4, 1);
    seq_accent_db(&s, 3);                /* 6 + 3 = 9 */
    CHECK(seq_pattern(&s)->accent == 9);
    CHECK(seq_shuffle(&s, 8) == 8 && seq_shuffle(&s, 100) == SEQ_SHUF_MAX);
    seq_shuffle(&s, -4);                 /* 8 */
    seq_start(&s);
    h = step(&s);
    CHECK(h.step == 0 && h.semis == 0 && h.db == 0 && !h.accent && h.shuf == 0);
    h = step(&s);
    CHECK(h.step == 1 && (h.tracks & 1) && h.semis == 3 && h.shuf == 8);
    steps(&s, 2);
    h = step(&s);
    CHECK(h.step == 4 && h.accent && h.db == 3 && h.shuf == 0);   /* -6 + 9 */
    h = step(&s);
    CHECK(h.step == 5 && !(h.tracks & 1) && h.shuf == 8);          /* (an odd step with no kick: still late) */
    seq_accent(&s, 4, 0);
    seq_start(&s);
    steps(&s, 4);
    h = step(&s);
    CHECK(h.step == 4 && !h.accent && h.db == -6);

    /* the tracks: each has its own steps; a hit carries the tracks that sound, and the drums take the accent only */
    seq_init(&s);
    seq_toggle(&s, 6, 4);                /* CH on step 5 */
    seq_toggle(&s, 1, 4);                /* SD on step 5 */
    CHECK(seq_edit(&s)->on[6] == 0x10 && seq_edit(&s)->on[1] == 0x10 && seq_edit(&s)->on[0] == 0x1111);
    seq_accent(&s, 4, 1);
    seq_accent_db(&s, 3);                /* 6 + 3 = 9 */
    seq_start(&s);
    steps(&s, 4);
    h = step(&s);
    CHECK(h.step == 4 && h.tracks == ((1u << 0) | (1u << 1) | (1u << 6)) && h.acc_db == 9 && h.db == 9);
    h = step(&s);
    CHECK(h.step == 5 && h.tracks == 0 && h.acc_db == 0);

    /* a pattern chosen mid-loop is taken at the loop's end; so is a variation */
    seq_init(&s);
    seq_select(&s, 1, 0);
    seq_toggle(&s, 0, 2);                /* 2A: a kick on step 3 */
    seq_select(&s, 0, 0);
    seq_start(&s);
    steps(&s, 4);                        /* steps 0..3 of 1A */
    seq_select(&s, 1, 0);
    h = step(&s);
    CHECK(h.step == 4 && s.cur_pat == 0 && (h.tracks & 1));        /* (still 1A) */
    steps(&s, 11);                       /* the end of the loop */
    h = step(&s);
    CHECK(h.step == 0 && s.cur_pat == 1 && !(h.tracks & 1));       /* 2A: no kick on step 1 */
    steps(&s, 1);
    h = step(&s);
    CHECK(h.step == 2 && (h.tracks & 1));
    seq_select(&s, 1, 1);                /* 2B, empty: from the next loop */
    steps(&s, 13);
    CHECK(s.cur_var == 0);
    h = step(&s);
    CHECK(h.step == 0 && s.cur_var == 1 && !h.tracks);

    /* chained: A, B, A, B... from the loop it was chosen at, whichever is chosen; a new start begins with A */
    seq_init(&s);
    seq_select(&s, 0, 1);
    seq_toggle(&s, 0, 1);                /* 1B: a kick on step 2 only */
    CHECK(seq_chain(&s, 1) == 1);
    seq_select(&s, 0, 1);
    seq_start(&s);
    for (i = 0; i < 4; i++) {
        h = step(&s);
        CHECK(h.step == 0 && s.cur_var == i % 2);
        h = step(&s);
        CHECK(h.step == 1 && (h.tracks & 1) == (unsigned)(i % 2));
        steps(&s, 14);
    }
    CHECK(seq_chain(&s, -1) == 0 && seq_chain(&s, -1) == 1);

    /* Silent clock catch-up has the same position, A/B transition and queued selection as stepping every pulse. */
    seq_init(&s);
    seq_select(&s, 0, 0);
    seq_last(&s, -13);                    /* 1A: three steps */
    seq_chain(&s, 1);
    seq_select(&s, 0, 1);
    seq_last(&s, -11);                    /* 1B: five steps */
    seq_select(&s, 1, 0);
    seq_last(&s, -12);                    /* queued 2A: four steps */
    fast = s;
    seq_start(&s);
    seq_start(&fast);
    for (i = 0; i < 100001; i++)
        step(&s);
    seq_skip(&fast, 100001);
    CHECK(s.pos == fast.pos && s.cur_pat == fast.cur_pat && s.cur_var == fast.cur_var && s.loops == fast.loops);
    CHECK(s.sel_pat == fast.sel_pat && s.sel_var == fast.sel_var);
    h = step(&s);
    h2 = step(&fast);
    CHECK(h.step == h2.step && h.tracks == h2.tracks);

    /* A queued variation must be taken at its boundary before a whole-loop shortcut is used. */
    seq_init(&s);
    seq_last(&s, -13);                    /* A: three steps */
    seq_select(&s, 0, 1);
    seq_last(&s, -11);                    /* B: five steps */
    seq_toggle(&s, 1, 4);
    seq_select(&s, 0, 0);
    seq_start(&s);
    step(&s);
    seq_select(&s, 0, 1);
    fast = s;
    for (i = 0; i < 6; i++)
        step(&s);
    seq_skip(&fast, 6);
    CHECK(s.pos == fast.pos && s.cur_pat == fast.cur_pat && s.cur_var == fast.cur_var && s.loops == fast.loops);
    h = step(&s);
    h2 = step(&fast);
    CHECK(h.step == h2.step && h.tracks == h2.tracks && (h2.tracks & 2u));

    /* Enabling A/B chaining mid-variation must normalize loop parity before skipping a pair. */
    seq_init(&s);
    seq_select(&s, 0, 0);
    seq_last(&s, -13);
    seq_select(&s, 0, 1);
    seq_last(&s, -11);
    seq_start(&s);
    step(&s);                             /* currently unchained B, loops 0 */
    seq_chain(&s, 1);
    fast = s;
    for (i = 0; i < 8; i++)
        step(&s);
    seq_skip(&fast, 8);
    CHECK(s.pos == fast.pos && s.cur_var == fast.cur_var && s.loops == fast.loops);

    /* copy A over B, then clear B */
    seq_init(&s);
    seq_select(&s, 0, 0);
    seq_tune(&s, 3, 5);
    seq_accent(&s, 3, 1);
    seq_copy(&s);
    CHECK(s.d.pat[0].var[1].on[0] == 0x1111 && s.d.pat[0].var[1].tune[3] == 5 && s.d.pat[0].var[1].acc == 8);
    seq_select(&s, 0, 1);
    seq_clear(&s);
    CHECK(seq_edit(&s)->on[0] == 0 && seq_edit(&s)->tune[3] == 0 && seq_edit(&s)->acc == 0 && seq_edit(&s)->last == 16);
    CHECK(s.d.pat[0].var[0].on[0] == 0x1111 && s.d.pat[0].var[0].tune[3] == 5);   /* A untouched */

    /* a store: kept as it is, or not taken */
    seq_init(&s);
    seq_toggle(&s, 0, 7);
    CHECK(seq_valid(&s) && s.d.pat[0].var[0].on[0] == 0x1191);
    seq_init(&s);
    s.d.pat[2].var[1].last = 0;
    s.d.pat[2].var[1].tune[5] = 100;
    s.d.pat[2].var[1].lvl[5] = 7;
    s.d.pat[2].shuffle = 99;
    s.d.pat[2].accent = 99;
    s.d.pat[2].chain = 2;
    CHECK(seq_valid(&s));                /* (values out of range are put in range) */
    CHECK(s.d.pat[2].var[1].last == 16 && s.d.pat[2].var[1].tune[5] == SEQ_TUNE_MAX && s.d.pat[2].var[1].lvl[5] == 0);
    CHECK(s.d.pat[2].shuffle == SEQ_SHUF_MAX && s.d.pat[2].accent == SEQ_ACC_MAX && s.d.pat[2].chain == 1);
    s.d.magic ^= 1;
    CHECK(!seq_valid(&s));
    seq_init(&s);
    s.d.pat_size++;                      /* a layout that changed */
    CHECK(!seq_valid(&s));
    seq_init(&s);
    s.d.version++;
    CHECK(!seq_valid(&s));
    CHECK(sizeof(seq_store_t) <= 3840);  /* what an object holds (PLAT_STORE_MAX) */

    if (fails)
        return 1;
    printf("ok seq\n");
    return 0;
}
