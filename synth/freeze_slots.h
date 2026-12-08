/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef MS_FREEZE_SLOTS_H
#define MS_FREEZE_SLOTS_H
#include "pool.h"
#include "freeze.h"
/* Four derived caches, one shared render job. Serialized calls only.
 * Destination memory is externally owned and must stay immutable while
 * referenced. Use separate buffers for each track; no source overlap.
 * Stop/detach with ms_slots_bank before replacing source storage.
 * No physical flash erase/program or allocation in this module. */
typedef struct {
    ms_cache cache[MS_TRACKS];
    ms_freeze_job job;
    uint8_t busy, track;
} ms_slots;
void ms_slots_init(ms_slots *);
void ms_slots_bank(ms_slots *,ms_pool *,const ms_bank *);
int ms_slots_begin(ms_slots *,ms_pool *,unsigned track,int16_t *,size_t capacity,
                   uint32_t frames,unsigned loop,uint32_t start,uint32_t crossfade);
/* -1 rejected/invalidated, 0 pending, 1 generated and installed. */
int ms_slots_step(ms_slots *,ms_pool *,uint32_t budget);
void ms_slots_cancel(ms_slots *);
int ms_slots_unfreeze(ms_slots *,ms_pool *,unsigned track);
int ms_slots_activate(ms_slots *,ms_pool *,unsigned track);
#endif
