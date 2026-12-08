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
enum { MS_LFOS=4, MS_ROUTES=16 };
enum { MS_TRI, MS_SAW, MS_SQUARE };
enum { MS_MOD_GAIN, MS_MOD_RATE, MS_MOD_FOLD, MS_MOD_SCAN, MS_MOD_PHASE };
/* Sources 0..3: LFOs; 4..7: oscillator signals from the previous frame. */
enum { MS_SOURCE_OSC=MS_LFOS, MS_SOURCES=MS_LFOS+MS_PCM_OSCS };
enum { MS_MODE_PCM, MS_MODE_TABLE, MS_MODE_GRAIN };
/* Table consists of adjacent equal power-of-two cycles in a source sample.
 * first is a sample frame, cycles 1..256, log2 size 4..11, scan Q15. */
typedef struct {
    uint32_t first;
    uint16_t cycles, scan;
    uint8_t mode, log2_size;
} ms_wave;
enum { MS_GRAIN_TRI, MS_GRAIN_SOFT };
/* Q15 positions/depths; scan is signed position change per grain.
 * Size 2^log2_size output frames; density 0..32768 selects 1..2 overlap.
 * Pitch jitter is relative rate +/- up to 50%, reverse is probability. */
typedef struct {
    uint16_t position, spread, density, pitch_jitter, reverse;
    int16_t scan;
    uint8_t log2_size, window;
} ms_grain;
typedef struct { uint32_t increment; uint8_t shape; } ms_lfo;
typedef struct { uint8_t source, target, osc; int16_t amount; } ms_route;
typedef struct {
    ms_osc_recipe osc[MS_PCM_OSCS];
    uint8_t interaction, routes;
    uint16_t fold; /* Q15: zero bypass, max ~4x drive before folding */
    ms_lfo lfo[MS_LFOS];
    ms_route route[MS_ROUTES];
    ms_wave wave[MS_PCM_OSCS];
    ms_grain grain[MS_PCM_OSCS];
} ms_recipe;
typedef struct { uint32_t phase[MS_LFOS]; int16_t prev[MS_PCM_OSCS]; } ms_mod_state;
typedef struct {
    const ms_bank *bank;
    uint64_t generation;
    ms_recipe recipe;
    uint8_t count, index[MS_PCM_OSCS], lfo_mask, audio_mask, wave_mask, grain_mask;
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
    const ms_plan *dry_plan; /* NULL for frozen playback */
    ms_mod_state mod;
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
/* Shared source DSP for the standalone voice, pool and offline renderer.
 * The compact reader order must match plan.index. NULL plan is plain PCM. */
int32_t ms_dry_tick(const ms_plan *,ms_mod_state *,ms_pcm_voice *const *,
                    const uint16_t *,unsigned count,unsigned interaction,unsigned *sounding);
void ms_voice_release(ms_voice *);
int32_t ms_voice_next(ms_voice *, const ms_live *);
#endif
