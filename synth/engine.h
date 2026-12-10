/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef MASHINA_SYNTH_ENGINE_H
#define MASHINA_SYNTH_ENGINE_H
#include "pcm.h"
enum { MS_ADD, MS_RING, MS_PAIRS };
enum { MS_PAIR_ADD, MS_PAIR_RING, MS_PAIR_AM, MS_PAIR_DIFF, MS_PAIR_XFADE };
enum { MS_PAIRS_COUNT=2 };
/* Bank and sample memory must remain stable while voices are active.
 * Stop voices before replacing the bank, then advance its generation.
 * Persistent bank content identity is a later storage feature. */
typedef struct { ms_pcm_sample slot[MS_SAMPLE_SLOTS]; uint64_t generation; uint16_t sample_rate[MS_SAMPLE_SLOTS] /* zero means 44100 for legacy fixtures */; } ms_bank;
typedef struct {
    uint8_t enabled, slot;
    uint16_t gain;
    uint32_t rate_q16;
} ms_osc_recipe;
enum { MS_LFOS=4, MS_ENVS=4, MS_ROUTES=16, MS_ENV_MAX_FRAMES=441000 };
enum { MS_TRI, MS_SAW, MS_SQUARE };
enum { MS_MOD_GAIN, MS_MOD_RATE, MS_MOD_FOLD, MS_MOD_SCAN, MS_MOD_PHASE,
       MS_MOD_CUTOFF, MS_MOD_RESONANCE, MS_MOD_DRIVE, MS_MOD_PAIR_AMOUNT, MS_MOD_PAIR_LEVEL };
/* Sources 0..3 LFO, 4..7 previous-frame OSC, 8..11 timed envelopes. */
enum { MS_ROUTE_OFF=255 };
enum { MS_SOURCE_OSC=MS_LFOS, MS_SOURCE_ENV=MS_LFOS+MS_PCM_OSCS, MS_SOURCES=MS_SOURCE_ENV+MS_ENVS };
enum { MS_MODE_PCM, MS_MODE_TABLE, MS_MODE_GRAIN };
enum { MS_PCM_BANK_LOOP, MS_PCM_ONESHOT, MS_PCM_REGION_LOOP };
/* Normalized source region: end=0 is full length (default). Reverse
 * uses the same region and loop boundaries. No copied PCM. */
typedef struct { uint16_t start,end; uint8_t loop,reverse; } ms_pcm_edit;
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
/* Deterministic time envelope: attack to 1, hold, decay to end level.
 * No dependency on note-off, so the whole trajectory is freezable.
 * Separate live amplitude envelope still controls note release. */
typedef struct { uint32_t attack,hold,decay; uint16_t end; } ms_mod_env;
typedef struct { uint32_t attack_step,decay_step; } ms_env_plan;
enum { MS_FILTER_OFF, MS_FILTER_LP, MS_FILTER_HP, MS_FILTER_BP, MS_FILTER_NOTCH };
/* One post-oscillator resonant filter in the baked synthesis graph.
 * Q15 cutoff, resonance, drive; OFF is exact bypass. */
typedef struct { uint16_t cutoff,resonance,drive; uint8_t mode; } ms_synth_filter;
typedef struct { int32_t low,band; } ms_filter_state;
/* Fixed topology OSC1/2 and OSC3/4. No per-voice pair state.
 * amount and level are Q15. Each pair has an independent output level.
 * For pair modulation destinations, route.osc addresses pair 0 or 1. */
typedef struct { uint16_t amount,level; uint8_t mode; } ms_pair;
typedef struct { uint8_t source, target, osc; int16_t amount; } ms_route;
typedef struct {
    ms_osc_recipe osc[MS_PCM_OSCS];
    uint8_t interaction, routes;
    uint16_t fold; /* Q15: zero bypass, max ~4x drive before folding */
    ms_lfo lfo[MS_LFOS];
    ms_route route[MS_ROUTES];
    ms_wave wave[MS_PCM_OSCS];
    ms_grain grain[MS_PCM_OSCS];
    ms_mod_env env[MS_ENVS];
    ms_synth_filter filter;
    ms_pair pair[MS_PAIRS_COUNT];
    ms_pcm_edit pcm[MS_PCM_OSCS];
} ms_recipe;
typedef struct { uint32_t phase[MS_LFOS], age; int16_t prev[MS_PCM_OSCS]; ms_filter_state filter; } ms_mod_state;
typedef struct {
    const ms_bank *bank;
    uint64_t generation;
    ms_recipe recipe;
    ms_env_plan envelope[MS_ENVS];
    ms_pcm_sample region[MS_PCM_OSCS]; /* immutable trimmed descriptors */
    uint16_t route_mask;
    uint8_t route_count, route_index[MS_ROUTES]; /* compiled active connections only */
    uint8_t count, index[MS_PCM_OSCS], lfo_mask, audio_mask, wave_mask, grain_mask, env_mask, osc_mask, missing_mask, mismatch_mask, pcm_edit_mask;
} ms_plan;
typedef struct {
    const ms_bank *bank;
    uint64_t generation;
    ms_recipe recipe;
    ms_pcm_sample sample;
    uint16_t sample_rate; /* zero = 44100 */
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
enum { MS_AUDIO_RATE=44100, MS_MIN_RATE=8000 };
static inline unsigned ms_rate_hz(unsigned rate) { return rate?rate:MS_AUDIO_RATE; }
static inline int ms_rate_valid(unsigned rate) { return !rate||(rate>=MS_MIN_RATE&&rate<=MS_AUDIO_RATE); }
int ms_plan_compile(ms_plan *, const ms_bank *, const ms_recipe *);
int ms_plan_current(const ms_plan *);
unsigned ms_recipe_uses_slot(const ms_recipe *,unsigned slot);
int32_t ms_pair_mix(unsigned mode,int32_t a,int32_t b,int32_t amount);
int32_t ms_filter_tick(ms_filter_state *,unsigned mode,int32_t sample,int32_t cutoff,int32_t resonance,int32_t drive);
int32_t ms_mod_env_value(const ms_plan *,unsigned env,uint32_t frame);
int ms_cache_matches(const ms_cache *, const ms_plan *);
/* Root dry render, equal source lengths/loop geometry and unity rates only.
 * At transposed pitches, quantization and ring modulation can differ.
 * Caller supplies non-overlapping output memory and retains it for playback. */
int ms_freeze_root(ms_cache *, const ms_plan *, int16_t *, size_t);
int ms_voice_start(ms_voice *, const ms_plan *, uint32_t pitch, uint16_t velocity);
int ms_voice_start_sample(ms_voice *,const ms_pcm_sample *,unsigned rate,uint32_t pitch,uint16_t velocity);
int ms_voice_start_frozen(ms_voice *, const ms_plan *, const ms_cache *, uint32_t pitch, uint16_t velocity);
/* Shared source DSP for the standalone voice, pool and offline renderer.
 * The compact reader order must match plan.index. NULL plan is plain PCM. */
int32_t ms_dry_tick(const ms_plan *,ms_mod_state *,ms_pcm_voice *const *,
                    const uint16_t *,unsigned count,unsigned interaction,unsigned *sounding);
void ms_voice_release(ms_voice *);
int32_t ms_voice_next(ms_voice *, const ms_live *);
#endif
