/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef MS_FREEZE_STREAM_H
#define MS_FREEZE_STREAM_H
#include "pool.h"

enum { MS_STREAM_FRAMES=128 };
typedef struct {
    uint32_t frames, loop_start, crossfade;
    uint8_t loop;
    uint16_t sample_rate; /* 0 or 44100, 22050, 11025; all lengths in output frames */
    uint8_t pcm8;
} ms_render_spec;
typedef struct {
    uint32_t frames, loop_start, loop_end, crc;
    uint16_t sample_rate;
    uint8_t pcm8;
} ms_render_record;

/* All storage callbacks return 1 on success, 0 on failure.
 * Frozen extents share the source allocator, but must be disjoint from all
 * other extents, recipe storage and system flash. The backend owns range enforcement.
 * save_recipe and invalidate must be durable before erase begins.
 * commit writes a validity record LAST, after the verified payload. A boot
 * loader must require recipe/bank identity, geometry and CRC before mapping.
 * map exposes immutable little-endian bytes until invalidate/erase.
 * No flash driver is supplied by this portable module. */
typedef struct {
    void *ctx;
    int (*save_recipe)(void *,unsigned,const ms_recipe *,const ms_live *,const ms_render_spec *);
    int (*invalidate)(void *,unsigned);
    int (*erase)(void *,unsigned);
    int (*write)(void *,unsigned,uint32_t frame,const int16_t *,unsigned);
    int (*read)(void *,unsigned,uint32_t frame,int16_t *,unsigned);
    const void *(*map)(void *,unsigned);
    int (*commit)(void *,unsigned,const ms_recipe *,uint64_t bank_generation,const ms_render_record *);
    /* Side-effect-free preflight including reclaimable target extent.
     * reserve runs AFTER durable invalidation and BEFORE erase. */
    int (*fits)(void *,unsigned,uint32_t frames);
    int (*reserve)(void *,unsigned,uint32_t frames);
} ms_stream_io;

typedef struct {
    ms_cache cache[MS_TRACKS];
    ms_plan plan;
    ms_voice voice;
    ms_render_spec spec;
    ms_stream_io io;
    int16_t chunk[MS_STREAM_FRAMES];
    int16_t head[MS_STREAM_FRAMES];
    uint32_t written, verified, crc, verify_crc;
    int16_t fir[64]; /* shared offline decimator, no per-voice RAM */
    uint8_t fir_pos, fir_primed, decimation;
    uint8_t busy, track, was_enabled, export_only;
} ms_stream;

unsigned ms_render_rate(const ms_render_spec *);
int ms_render_spec_valid(const ms_render_spec *);
void ms_stream_init(ms_stream *,const ms_stream_io *);
/* confirmed=0 is a side-effect-free rejection. Must be called on the
 * control path with audio mutation serialized. Save first; mute only target;
 * invalidate then erase, before generating any waveform frames. */
int ms_stream_begin(ms_stream *,ms_pool *,unsigned track,const ms_render_spec *,unsigned confirmed);
/* Independent sample export: never attaches a cache or writes a project. */
int ms_stream_begin_export(ms_stream *,ms_pool *,unsigned track,const ms_render_spec *,unsigned confirmed);
/* Each call renders OR verifies at most 128 frames. No full-length RAM
 * sample. -1 failure/invalidated; 0 pending; 1 verified and activated. */
int ms_stream_step(ms_stream *,ms_pool *);
void ms_stream_cancel(ms_stream *,ms_pool *);
void ms_stream_bank(ms_stream *,ms_pool *,const ms_bank *);
#endif
