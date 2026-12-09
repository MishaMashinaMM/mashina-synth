/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef MS_SPACE_H
#define MS_SPACE_H
#include "pool.h"
/* Relative sector numbers, not physical flash addresses. One contiguous
 * extent per source or frozen sound, so real-time playback needs no extent lookup.
 * The backend owns durable records and validates data before restoring. */
typedef struct { uint32_t first,count; } ms_extent;
typedef struct {
    uint32_t sectors, sector_bytes;
    ms_extent track[MS_SAMPLE_SLOTS]; /* slot 0..7 S1..8; 8..11 F1..4 */
} ms_space;
enum { MS_SPACE_BAD, MS_SPACE_OK, MS_SPACE_FULL, MS_SPACE_FRAGMENTED };
typedef struct {
    uint32_t required, free_now, reclaim, available, largest;
    ms_extent place;
    uint8_t status;
} ms_space_info;
int ms_space_init(ms_space *,uint32_t sectors,uint32_t sector_bytes);
int ms_space_valid(const ms_space *);
int ms_space_restore(ms_space *,unsigned track,ms_extent);
/* Read-only preflight, treats target's old allocation as reclaimable.
 * bytes includes payload plus any in-extent metadata. Results in sectors. */
unsigned ms_space_plan(const ms_space *,unsigned track,uint32_t bytes,ms_space_info *);
int ms_space_release(ms_space *,unsigned track);
int ms_space_reserve(ms_space *,unsigned track,uint32_t bytes,ms_extent *);
/* Optional compaction proposal: a complete extent can be copied to a
 * disjoint earlier hole, verified, then switched by durable metadata.
 * Does not mutate allocation. May return 0 despite fragmentation. */
int ms_space_move(const ms_space *,unsigned *track,ms_extent *destination);
#endif
