/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef MS_PROJECT_STORE_H
#define MS_PROJECT_STORE_H
#include "nor_store.h"
enum { MS_PROJECT_TRACK_BYTES=384, MS_PROJECT_BYTES=MS_TRACKS*MS_PROJECT_TRACK_BYTES };
typedef struct {
    ms_recipe recipe;
    ms_live live;
    uint32_t direct_crc;
    uint16_t volume;
    int16_t pan;
    uint8_t configured,direct_slot,enabled,channel,low,high,vlow,vhigh;
} ms_project_track;
typedef struct {
    ms_project_track track[MS_TRACKS];
    uint8_t selected,local_all;
} ms_project;
void ms_project_default(ms_project *);
int ms_project_valid(const ms_project *);
int ms_project_capture(ms_project *,const ms_pool *,const ms_catalog *,unsigned selected,unsigned local_all);
/* Validate all four tracks and direct wave fingerprints before altering
 * the pool. Missing/changed direct waveform rejects the entire restore. */
int ms_project_apply(const ms_project *,ms_pool *,const ms_catalog *);
/* One versioned active project, dual-copy A/B journal. No legacy migration.
 * 1=loaded, 0=no project, -1=IO error. No automatic format. */
int ms_project_load(const ms_nor_io *,ms_project *,uint32_t *seq);
int ms_project_save(const ms_nor_io *,const ms_project *,unsigned authorized,uint32_t *seq);
#endif
