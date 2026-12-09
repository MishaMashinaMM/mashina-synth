/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef MS_PROJECT_STORE_H
#define MS_PROJECT_STORE_H
#include "nor_store.h"
enum { MS_PROJECT_SLOTS=4, MS_PROJECT_TRACK_BYTES=384, MS_PROJECT_BYTES=MS_TRACKS*MS_PROJECT_TRACK_BYTES };
typedef struct {
    ms_recipe recipe;
    ms_live live;
    ms_adsr adsr;
    uint32_t direct_crc;
    uint16_t volume;
    int16_t pan;
    uint8_t configured,direct_slot,direct_choice,enabled,channel,low,high,vlow,vhigh;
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
/* Four slots, two projects per redundant sector pair. No migration.
 * 1=loaded, 0=empty slot, -1=I/O error. No auto-format or writes on recall. */
int ms_project_load_slot(const ms_nor_io *,unsigned slot,ms_project *,uint32_t *seq);
int ms_project_save_slot(const ms_nor_io *,unsigned slot,const ms_project *,unsigned authorized,uint32_t *seq);
/* Compatibility wrappers for portable single-slot tests, address A. */
int ms_project_load(const ms_nor_io *,ms_project *,uint32_t *seq);
int ms_project_save(const ms_nor_io *,const ms_project *,unsigned authorized,uint32_t *seq);
/* Prevalidate with immutable catalog, then apply under audio exclusion.
 * No write/catalog changes may intervene. Prepared commit does not rehash PCM. */
int ms_project_preflight(const ms_project *,const ms_pool *,const ms_catalog *);
int ms_project_apply_prechecked(const ms_project *,ms_pool *,const ms_catalog *);
#endif
