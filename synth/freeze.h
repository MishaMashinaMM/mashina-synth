/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef MS_FREEZE_H
#define MS_FREEZE_H
#include "engine.h"
/* The firmware owns this job and a separate destination buffer. Never mutate
 * the plan, bank, or destination while referenced. Call outside audio ISR.
 * Root render uses the same dry DSP as live notes; filter and envelope stay live.
 * loop_start == 0 with crossfade == 0 and loop == 0 gives a one-shot. */
typedef struct {
    ms_plan plan;
    ms_voice voice;
    int16_t *dst;
    uint32_t frames, done, loop_start, crossfade, faded;
    uint8_t loop, active;
} ms_freeze_job;
int ms_freeze_begin(ms_freeze_job *,const ms_plan *,int16_t *,size_t capacity,
                    uint32_t frames,unsigned loop,uint32_t loop_start,uint32_t crossfade);
/* Return -1 invalidated, 0 more work, 1 finished. Bounded by budget frames,
 * including crossfade work. Cache is published only via finish. */
int ms_freeze_step(ms_freeze_job *,uint32_t budget);
int ms_freeze_finish(ms_freeze_job *,ms_cache *);
#endif
