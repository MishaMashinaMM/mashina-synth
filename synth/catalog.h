/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef MS_CATALOG_H
#define MS_CATALOG_H
#include "space.h"
#include "freeze_stream.h"
#include "bank.h"
#include "sample_name.h"
/* One catalog owns immutable mappings and all 64 disjoint allocations.
 * MSU2 is the universal sparse transport format.
 * Generation is stable across guarded per-slot changes. Full bank changes
 * still use ms_stream_bank. Calls are serialized with audio/control. */
typedef struct { ms_bank bank; ms_space space; uint8_t replacing,next_pcm8; char name[MS_SAMPLE_SLOTS][MS_SAMPLE_NAME],next_name[MS_SAMPLE_NAME]; } ms_catalog;
enum { MS_CATALOG_IN_USE=4 };
int ms_catalog_init(ms_catalog *,uint32_t sectors,uint32_t sector_bytes,uint64_t generation);
/* Read-only. A slot referenced by any configured recipe or another active
 * cache is locked. Target's own direct frozen playback may be detached
 * explicitly before replacement. No implicit rewriting of recipes. */
unsigned ms_catalog_preflight(const ms_catalog *,const ms_pool *,const ms_stream *,unsigned slot,uint32_t frames,ms_space_info *);
unsigned ms_catalog_preflight_format(const ms_catalog *,const ms_pool *,const ms_stream *,unsigned slot,uint32_t frames,unsigned pcm8,ms_space_info *);
/* Transaction backend owns durable invalidate/erase/write/verify/commit.
 * Publication only after successful verification; mapping must describe
 * the exact committed extent. Never calls flash hardware itself. */
int ms_catalog_invalidate(ms_catalog *,const ms_pool *,const ms_stream *,unsigned slot);
int ms_catalog_publish(ms_catalog *,unsigned slot,ms_extent,const ms_pcm_sample *,unsigned sample_rate);
/* Select any catalog waveform directly, preserving the editable recipe. */
int ms_catalog_play_direct(ms_catalog *,ms_pool *,ms_stream *,unsigned track,unsigned slot);
/* Safe external import of one sample using the same chunked IO contract.
 * Existing active/configured references must be detached before import.
 * Universal slots are absolute 0..63. No full waveform scratch. */
typedef struct {
    void *ctx;
    int (*invalidate)(void *,unsigned);
    int (*erase)(void *,unsigned,ms_extent);
    int (*write)(void *,unsigned,ms_extent,uint32_t,const int16_t *,unsigned);
    int (*read)(void *,unsigned,ms_extent,uint32_t,int16_t *,unsigned);
    const void *(*map)(void *,unsigned,ms_extent);
    int (*commit)(void *,unsigned,ms_extent,const ms_render_record *);
} ms_catalog_io;
/* Caller owns immutable nonoverlapping input until return. This synchronous
 * control-path operation streams at most 128 frames per write/read. */
int ms_catalog_import(ms_catalog *,ms_pool *,ms_stream *,unsigned slot,const ms_pcm_sample *,unsigned sample_rate,const ms_catalog_io *,unsigned confirmed);
/* Adapter makes FREEZE and external import share precisely the same
 * physical allocation and transaction callbacks. The durable recipe writer
 * must save provenance separately before target invalidation. */
typedef struct {
    ms_catalog *catalog;
    ms_pool *pool;
    ms_stream *stream;
    ms_catalog_io io;
    unsigned destination;
    int (*save_recipe)(void *,unsigned,const ms_recipe *,const ms_live *,const ms_render_spec *);
    uint8_t pcm8;
} ms_catalog_freezer;
int ms_catalog_connect_freezer(ms_catalog_freezer *,ms_catalog *,ms_pool *,ms_stream *,const ms_catalog_io *,
    int (*save_recipe)(void *,unsigned,const ms_recipe *,const ms_live *,const ms_render_spec *));
int ms_catalog_freeze_begin(ms_catalog_freezer *,unsigned track,unsigned destination,const ms_render_spec *,unsigned confirmed);
int ms_catalog_render_begin(ms_catalog_freezer *,unsigned track,unsigned destination,const ms_render_spec *,unsigned confirmed);
/* Complete portable bank transfer. Sparse import is a merge: unlisted
 * slots are untouched. All included slots are validated and simulated
 * before the first erase; individual slots are transactional, not the
 * entire bank. completed is an absolute slot bitmask on return. */
int ms_catalog_import_bank(ms_catalog *,ms_pool *,ms_stream *,const uint8_t *,size_t,
    const ms_catalog_io *,unsigned confirmed,uint64_t *completed);
/* Export a sparse 64-bit slot mask. Mask 0
 * means all populated entries. Writer consumes bytes synchronously.
 * Catalog mappings must remain immutable during export. */
typedef int (*ms_catalog_sink)(void *,const uint8_t *,size_t);
int ms_catalog_export(const ms_catalog *,uint64_t mask,ms_catalog_sink,void *);
#endif
