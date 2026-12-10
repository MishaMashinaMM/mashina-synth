/* SPDX-License-Identifier: GPL-3.0-only */
#include "pcm.h"

int ms_pcm_valid(const ms_pcm_sample *s)
{
    if (!s || !s->data || !s->frames || s->pcm8>1 || s->frames>UINT32_MAX/2u) return 0;
    if (!s->loop_end) return s->loop_start == 0;
    return s->loop_start < s->loop_end && s->loop_end <= s->frames;
}
int ms_pcm_start(ms_pcm_voice *v, const ms_pcm_sample *s, uint32_t step_q16)
{
    if (!v) return 0;
    *v = (ms_pcm_voice){0};
    if (!ms_pcm_valid(s) || !step_q16) return 0;
    v->sample = s;
    v->step_q16 = step_q16;
    v->active = 1;
    return 1;
}
int32_t ms_pcm_next(ms_pcm_voice *v)
{
    if (!v || !v->active) return 0;
    const ms_pcm_sample *s = v->sample;
    uint32_t i = (uint32_t)(v->phase_q16 >> 16);
    if (i >= s->frames) { v->active = 0; return 0; }
    uint32_t j = i + 1;
    if (s->loop_end && j == s->loop_end) j = s->loop_start;
    else if (j >= s->frames) j = i;
    int32_t a = ms_pcm_at(s,i), b = ms_pcm_at(s,j);
    uint32_t frac = (uint32_t)(v->phase_q16 & 65535u);
    /* Weighted sum avoids signed shift and fits int32 even at full scale. */
    int32_t y = (a * (int32_t)(65536u-frac) + b * (int32_t)frac) / 65536;
    uint64_t p = v->phase_q16 + v->step_q16;
    if (s->loop_end) {
        uint64_t end = (uint64_t)s->loop_end << 16;
        if (p >= end) {
            uint64_t lo = (uint64_t)s->loop_start << 16;
            uint64_t span = end-lo;
            uint64_t over = p-end;
            /* Normal wrap does not need division. If over >= span, both fit
             * in 32 bits because over is less than the 32-bit step. */
            p = lo + (over < span ? over : (uint32_t)over % (uint32_t)span);
        }
    } else if (p >= ((uint64_t)s->frames << 16)) {
        v->active = 0;
    }
    v->phase_q16 = p;
    return y;
}
int ms_freeze_mix_aligned(int16_t *out, const int16_t *const *src,
                          const uint16_t *gain, size_t count, size_t frames)
{
    if (!out || !src || !gain || !count || count > MS_PCM_OSCS || !frames)
        return 0;
    uint32_t total = 0;
    for (size_t j=0; j<count; ++j) {
        if (!src[j]) return 0;
        total += gain[j];
    }
    if (total > MS_PCM_ONE) return 0;
    for (size_t i=0; i<frames; ++i) {
        int32_t acc = 0;
        for (size_t j=0; j<count; ++j)
            acc += (int32_t)src[j][i] * gain[j];
        out[i] = (int16_t)(acc / MS_PCM_ONE);
    }
    return 1;
}
