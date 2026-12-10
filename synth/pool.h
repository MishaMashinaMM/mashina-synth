/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef MASHINA_SYNTH_POOL_H
#define MASHINA_SYNTH_POOL_H
#include "engine.h"

/* Engineering limits, not measured hardware polyphony. No dynamic allocation.
 * One shared reader pool: a frozen note uses one reader rather than four.
 * Admission and graph mutation are serialized. Disjoint note-mask renders
 * may run concurrently after the caller snapshots ownership. */
enum { MS_TRACKS=4, MS_NOTES=24, MS_READERS=48, MS_PER_TRACK=6, MS_NONE=255,
       MS_FROZEN_COST=2, MS_DEFAULT_COST_BUDGET=112 };
typedef struct {
    ms_pcm_voice pcm;
    uint16_t gain;
    uint8_t owner;
} ms_reader;
typedef struct {uint16_t attack_ms,decay_ms,sustain,release_ms;uint8_t enabled;} ms_adsr;
typedef struct {uint32_t level,step,left;uint8_t stage;} ms_amp_state;
void ms_adsr_default(ms_adsr *);
int ms_adsr_valid(const ms_adsr *);
typedef struct {
    uint8_t track, key, count, interaction, reader[MS_PCM_OSCS];
    uint8_t active, released, frozen, cost;
    ms_mod_state mod;
    ms_amp_state amp;
    uint16_t env, velocity;
    int32_t filter,last;
    uint32_t age;
} ms_note;
typedef struct {
    ms_recipe recipe;
    ms_plan plan;
    const ms_cache *cache;
    ms_live live;
    ms_adsr adsr;
    uint16_t volume;
    int16_t pan;
    uint8_t channel, enabled, low, high, vlow, vhigh, configured, note_limit, direct_slot, direct_choice; /* MS_NONE = synthesis/cache */
} ms_part;
typedef struct {
    const ms_bank *bank;
    uint64_t generation;
    ms_part part[MS_TRACKS];
    ms_note note[MS_NOTES];
    ms_reader reader[MS_READERS];
    uint32_t age;
    int32_t shed_tail[MS_TRACKS];
    uint8_t shed_frames[MS_TRACKS];
    uint8_t reader_budget, note_budget;
    uint16_t cost_budget; /* zero disables weighted admission */
} ms_pool;
void ms_pool_init(ms_pool *, unsigned notes, unsigned readers);
void ms_pool_panic(ms_pool *);
/* Call before freeing/mutating old bank or caches. Keeps recipes; recompiles
 * against the new bank, disables stale caches, stops all sounding notes. */
void ms_pool_bank(ms_pool *, const ms_bank *);
int ms_pool_patch(ms_pool *, unsigned track, const ms_recipe *, const ms_cache *);
/* Direct PCM selection preserves the independently editable recipe. */
int ms_pool_select_direct(ms_pool *,unsigned track,unsigned slot);
int ms_pool_edit_patch(ms_pool *,unsigned track,const ms_recipe *);
int ms_pool_select_synth(ms_pool *,unsigned track);
void ms_pool_stop_track(ms_pool *, unsigned track);
unsigned ms_pool_note_on(ms_pool *, unsigned track, unsigned key, unsigned velocity, uint32_t pitch_q16);
void ms_pool_note_off(ms_pool *, unsigned track, unsigned key);
unsigned ms_pool_midi_on(ms_pool *, unsigned channel, unsigned key, unsigned velocity);
void ms_pool_midi_off(ms_pool *, unsigned channel, unsigned key);
/* Render one mono track, for later integration with inherited mixer/FX. */
unsigned ms_pool_render_track(ms_pool *, unsigned track, int32_t *out, size_t frames);
/* Snapshot/split on core 0; each worker owns disjoint notes and readers.
 * Output has MS_TRACKS rows of stride samples; counts are private per worker.
 * Caller must validate bank and finish all mutation before dispatch. */
uint32_t ms_pool_active_mask(const ms_pool *);
uint32_t ms_pool_split_mask(const ms_pool *,uint32_t active,unsigned secondary_cost);
void ms_pool_render_mask(ms_pool *,uint32_t mask,int32_t *out,size_t stride,size_t frames,unsigned counts[MS_TRACKS]);
unsigned ms_pool_trim_cost(ms_pool *,unsigned target);
unsigned ms_pool_has_tail(const ms_pool *);
unsigned ms_pool_render_tail(ms_pool *,unsigned track,int32_t *out,size_t frames);
typedef struct {uint16_t cap,calm,hot;uint8_t mode;} ms_governor;
void ms_pool_govern(ms_pool *,ms_governor *,int over,int hot,int under,int shed,unsigned mode);
/* Standalone stereo mix, with saturation at the final output only. */
void ms_pool_render(ms_pool *, int16_t *stereo, size_t frames);
unsigned ms_pool_notes(const ms_pool *);
unsigned ms_pool_track_notes(const ms_pool *,unsigned track);
/* Set six-note admission ceiling on every track; call with pool stopped. */
void ms_pool_performance_limits(ms_pool *);
unsigned ms_pool_readers(const ms_pool *);
unsigned ms_pool_cost(const ms_pool *);
unsigned ms_plan_cost(const ms_plan *);
/* Call only with all notes stopped. Zero disables heuristic cost limit. */
int ms_pool_set_cost_budget(ms_pool *,unsigned);
uint32_t ms_midi_pitch(unsigned key); /* root MIDI 60, same sample/output rate */
#endif
