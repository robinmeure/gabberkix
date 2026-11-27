/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Presethead */
/* The step sequencer: patterns and the playhead, in the style of the TR-8S and TR-6S. No platform here: app.c clocks
 * it (seq_step, once a step, from the audio side) and edits it (the rest, from the main loop).
 *
 * A pattern has two variations (A, B) of up to 16 steps; each step of each track is on or off, and the kick's steps
 * also carry a pitch and a level, and an accent (its own track, as on the TRs: a level added to the step). The last
 * step, the shuffle, the accent's size and whether A and B chain (A, B, A, B...) belong to the pattern. Which
 * pattern and variation play is chosen at any time, and taken at the end of the loop. The tracks are the 909's eleven
 * (BD first): BD is the kick engine, the others the Detroit-909 samples (app/drums). A step's pitch and level are the
 * kick's; the other tracks take only the accent. */
#ifndef SEQ_H
#define SEQ_H
#include <stdint.h>

#define SEQ_STEPS 16
#define SEQ_TRACKS 11                    /* BD SD LT MT HT RS CP CH OH CC RC */
#define SEQ_PATS 8
#define SEQ_VARS 2
#define SEQ_PPS 6                        /* MIDI clock pulses per step: sixteenths, 24 a beat */
#define SEQ_TUNE_MAX 12                  /* a step's pitch: semitones, either way */
#define SEQ_LVL_MIN (-18)                /* a step's level: dB, down from the pattern's */
#define SEQ_SHUF_MAX 12                  /* shuffle: quarters of a pulse an odd step is late (3 pulses at most) */
#define SEQ_ACC_MAX 12                   /* an accent adds up to this many dB */
#define SEQ_NONE 255                     /* the playhead before the first step */
#define SEQ_MAGIC 0x31514553u            /* "SEQ1" */
#define SEQ_VERSION 1

typedef struct {
    uint16_t on[SEQ_TRACKS];             /* a bit a step, per track */
    uint16_t acc;                        /* the accent track */
    uint8_t last;                        /* the last step, 1..16 */
    uint8_t pad;
    int8_t tune[SEQ_STEPS];              /* the kick's steps: semitones */
    int8_t lvl[SEQ_STEPS];               /* and dB, -18..0 */
} seq_var_t;

typedef struct {
    seq_var_t var[SEQ_VARS];
    uint8_t shuffle;                     /* 0..12 */
    uint8_t accent;                      /* dB, 0..12 */
    uint8_t chain;                       /* A, B, A, B... */
    uint8_t pad;
} seq_pat_t;

typedef struct {                         /* what OBJ_PATTERNS holds */
    uint32_t magic;
    uint16_t version;
    uint16_t pat_size;                   /* sizeof(seq_pat_t): a layout that changed is not loaded */
    seq_pat_t pat[SEQ_PATS];
} seq_store_t;

typedef struct {
    seq_store_t d;
    volatile uint8_t sel_pat, sel_var;   /* chosen (the main loop), taken at the end of the loop (the audio side) */
    volatile uint8_t pos;                /* the playhead: the step just played, SEQ_NONE before the first */
    uint8_t cur_pat, cur_var, loops;     /* what plays; loops: finished since the pattern began */
} seq_t;

typedef struct {                         /* one step, as seq_step hands it to the sound */
    uint16_t tracks;                     /* a bit a track that sounds */
    uint8_t step, accent;
    int8_t semis;                        /* the kick's pitch from the step */
    int8_t db;                           /* the kick's level: the step's, plus the accent's */
    int8_t acc_db;                       /* the other tracks' level: the accent's alone */
    uint8_t shuf;                        /* how late: quarters of a pulse */
} seq_hit_t;

void seq_init(seq_t *s);                 /* empty, but pattern 1A: the kick on every beat */
int seq_valid(seq_t *s);                 /* after a load: 1 and every value in range, 0 and unusable */
void seq_start(seq_t *s);                /* the next seq_step is step 1 of what is chosen */
void seq_step(seq_t *s, seq_hit_t *h);   /* advance one step; what it holds */
void seq_skip(seq_t *s, unsigned steps); /* advance silently, in work bounded by one A/B pair after normalizing */

seq_pat_t *seq_pattern(seq_t *s);        /* the chosen pattern, and the chosen variation (what is edited) */
seq_var_t *seq_edit(seq_t *s);
void seq_select(seq_t *s, int pat, int var);
void seq_toggle(seq_t *s, unsigned track, unsigned step);
int seq_tune(seq_t *s, unsigned step, int d);   /* each returns the new value */
int seq_level(seq_t *s, unsigned step, int d);
void seq_accent(seq_t *s, unsigned step, int on);
int seq_last(seq_t *s, int d);
int seq_shuffle(seq_t *s, int d);
int seq_accent_db(seq_t *s, int d);
int seq_chain(seq_t *s, int on);         /* on: 0, 1, or -1 to flip */
void seq_clear(seq_t *s);                /* the chosen variation */
void seq_copy(seq_t *s);                 /* the chosen variation over the other */
void seq_duplicate(seq_t *s, unsigned source, unsigned destination);
void seq_restore_factory(seq_t *s, unsigned pattern);
void seq_copy_pattern(seq_pat_t *destination, const seq_pat_t *source);
#endif
