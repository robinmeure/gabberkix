/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Presethead */
/* The sequencer's drums: the ten Detroit-909 voices (drum_samples.h, MIT, from the pinned WAVs in assets/detroit-909),
 * as the sequencer's tracks 1..10 (SD LT MT HT RS CP CH OH CC RC). The kick, track 0, is the kick engine, not here.
 * No platform: app.c calls drums_hit from the audio interrupt, and drums_render adds the voices to the mono buffer. */
#ifndef DRUMS_H
#define DRUMS_H
#include <stdint.h>

#define DRUMS_VOICES 10u

/* a voice from its start, at gain (1.0: its own level in the sample table). A closed hat chokes an open one. */
void drums_hit(unsigned voice, float gain);
/* adds the voices that sound to out[0..n) */
void drums_render(float *out, unsigned n);
int drums_sounding(void);
void drums_reset(void);
#endif
