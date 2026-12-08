/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef MASHINA_SYNTH_ENGINE_H
#define MASHINA_SYNTH_ENGINE_H
#include "pcm.h"
enum { MS_ADD, MS_RING };
/* Bank and sample memory must remain stable while voices are active.
 * Stop voices before replacing the bank, then advance its generation.
 * Persistent bank content identity is a later storage feature. */
typedef struct { ms_pcm_sample slot[MS_PCM_SLOTS]; uint64_t generation; } ms_bank;
typedef struct {
    uint8_t enabled, slot;
    uint16_t gain;
    uint32_t rate_q16;
} ms_osc_recipe;
typedef struct { ms_osc_recipe osc[MS_PCM_OSCS]; uint8_t interaction; } ms_recipe;
typedef struct {
    const ms_bank *bank;
    uint64_t generation;
    ms_recipe recipe;
    uint8_t count, index[MS_PCM_OSCS];
} ms_plan;
typedef struct {
    const ms_bank *bank;
    uint64_t generation;
    ms_recipe recipe;
    ms_pcm_sample sample;
    uint8_t valid;
} ms_cache;
typedef struct {
    ms_pcm_voice osc[MS_PCM_OSCS];
    uint16_t gain[MS_PCM_OSCS], env, velocity;
    int32_t filter;
    uint8_t count, interaction, active, released;
} ms_voice;
/* Q15 values; attack/release increments per output frame. */
typedef struct { uint16_t level, cutoff, attack, release; } ms_live;
int ms_plan_compile(ms_plan *, const ms_bank *, const ms_recipe *);
int ms_plan_current(const ms_plan *);
int ms_cache_matches(const ms_cache *, const ms_plan *);
/* Root dry render, equal source lengths/loop geometry and unity rates only.
 * At transposed pitches, quantization and ring modulation can differ.
 * Caller supplies non-overlapping output memory and retains it for playback. */
int ms_freeze_root(ms_cache *, const ms_plan *, int16_t *, size_t);
int ms_voice_start(ms_voice *, const ms_plan *, uint32_t pitch, uint16_t velocity);
int ms_voice_start_frozen(ms_voice *, const ms_plan *, const ms_cache *, uint32_t pitch, uint16_t velocity);
void ms_voice_release(ms_voice *);
int32_t ms_voice_next(ms_voice *, const ms_live *);
#endif
