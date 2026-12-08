/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef MASHINA_SYNTH_PCM_H
#define MASHINA_SYNTH_PCM_H
#include <stdint.h>
#include <stddef.h>
enum { MS_PCM_SLOTS = 8, MS_PCM_OSCS = 4, MS_PCM_ONE = 32768 };
/* Samples are signed PCM16 mono. loop_end is exclusive; zero disables loop.
 * The caller owns immutable sample data for the entire active voice lifetime. */
typedef struct {
    const int16_t *data;
    uint32_t frames, loop_start, loop_end;
} ms_pcm_sample;
typedef struct {
    const ms_pcm_sample *sample;
    uint64_t phase_q16;
    uint32_t step_q16;
    uint8_t active;
} ms_pcm_voice;
int ms_pcm_valid(const ms_pcm_sample *s);
int ms_pcm_start(ms_pcm_voice *v, const ms_pcm_sample *s, uint32_t step_q16);
int32_t ms_pcm_next(ms_pcm_voice *v);
/* Static aligned mix primitive: 1..4 equal-length mono sources, unsigned
 * Q15 weights summing to <= 1. Caller provides distinct output storage.
 * This is for offline render, not a general synthesis graph freeze. */
int ms_freeze_mix_aligned(int16_t *out, const int16_t *const *src,
                          const uint16_t *gain, size_t count, size_t frames);
#endif
