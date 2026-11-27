/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Presethead */
/* The drum voices: each plays its mu-law sample once, at the sample rate, from its start (see drums.h). */
#include "drums.h"
#include "drum_samples.h"

enum { VOICE_CH = 6, VOICE_OH = 7 };    /* SD LT MT HT RS CP CH OH CC RC: the closed hat is voice 6 */

typedef struct {
    uint32_t pos;
    float gain;
    uint8_t on;
} voice_t;

static voice_t voice[DRUMS_VOICES];

void drums_reset(void)
{
    unsigned v;
    for (v = 0; v < DRUMS_VOICES; v++)
        voice[v].on = 0;
}

int drums_sounding(void)
{
    unsigned v;
    for (v = 0; v < DRUMS_VOICES; v++)
        if (voice[v].on)
            return 1;
    return 0;
}

void drums_hit(unsigned v, float gain)
{
    if (v >= DRUMS_VOICES)
        return;
    if (v == VOICE_CH)
        voice[VOICE_OH].on = 0;
    voice[v].pos = 0;
    voice[v].gain = gain * (1.0f / 32768.0f);
    voice[v].on = 1;
}

void drums_render(float *out, unsigned n)
{
    unsigned v, i;
    for (v = 0; v < DRUMS_VOICES; v++) {
        voice_t *d = &voice[v];
        const drum_sample_t *s = &DRUM_SAMPLES[v];
        if (!d->on)
            continue;
        for (i = 0; i < n && d->pos < s->frames; i++, d->pos++)
            out[i] += (float)drum_ulaw[s->data[d->pos]] * d->gain;
        if (d->pos >= s->frames)
            d->on = 0;
    }
}
