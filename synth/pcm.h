/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef MASHINA_SYNTH_PCM_H
#define MASHINA_SYNTH_PCM_H
#include <stdint.h>
#include <stddef.h>
/* Native int16_t arrays and freeze buffers also use little-endian PCM. */
#if defined(__BYTE_ORDER__) && defined(__ORDER_LITTLE_ENDIAN__) && __BYTE_ORDER__ != __ORDER_LITTLE_ENDIAN__
#error "MASHINA SYNTH PCM requires a little-endian host"
#endif
/* Old fixture reader limits only; not limits on the universal catalog. */
enum { MS_PCM_SLOTS=8, MS_FROZEN_SLOTS=4, MS_SAMPLE_SLOTS=64, MS_PCM_OSCS=4, MS_PCM_ONE=32768 };
/* Samples are signed PCM16 mono. loop_end is exclusive; zero disables loop.
 * The caller owns immutable sample data for the entire active voice lifetime. */
typedef struct {
    const void *data; /* bytes of little-endian PCM16; may be unaligned */
    uint32_t frames, loop_start, loop_end;
    uint8_t pcm8; /* 0: PCM16 LE, 1: signed PCM8 */
} ms_pcm_sample;
static inline unsigned ms_pcm_stride(const ms_pcm_sample *s){return s->pcm8?1u:2u;}
static inline size_t ms_pcm_bytes(const ms_pcm_sample *s){return (size_t)s->frames*ms_pcm_stride(s);}
/* Two grain heads live in a reader; no copied source or heap. */
typedef struct {
    uint64_t phase[2];
    uint16_t age[2], pitch[2], countdown, cursor;
    uint32_t rng;
    uint8_t live, reverse, next;
} ms_grain_state;
typedef struct {
    const ms_pcm_sample *sample;
    uint64_t phase_q16;
    uint32_t step_q16;
    uint8_t active;
    ms_grain_state grain;
} ms_pcm_voice;
/* Read a validated frame; no type punning, aligned loads or RAM copy required. */
static inline int32_t ms_pcm_at(const ms_pcm_sample *s,uint32_t i)
{
    if(s->pcm8){unsigned v=((const uint8_t *)s->data)[i];return (v<128?(int32_t)v:(int32_t)v-256)*256;}
    const uint8_t *p=(const uint8_t *)s->data+(size_t)i*2u;
    uint32_t u=(uint32_t)p[0]|(uint32_t)p[1]<<8;
    return u>=32768u?(int32_t)u-65536:(int32_t)u;
}
int ms_pcm_valid(const ms_pcm_sample *s);
int ms_pcm_start(ms_pcm_voice *v, const ms_pcm_sample *s, uint32_t step_q16);
int32_t ms_pcm_next(ms_pcm_voice *v);
/* Static aligned mix primitive: 1..4 equal-length mono sources, unsigned
 * Q15 weights summing to <= 1. Caller provides distinct output storage.
 * This is for offline render, not a general synthesis graph freeze. */
int ms_freeze_mix_aligned(int16_t *out, const int16_t *const *src,
                          const uint16_t *gain, size_t count, size_t frames);
#endif
