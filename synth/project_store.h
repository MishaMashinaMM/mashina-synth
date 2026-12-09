/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef MS_PROJECT_STORE_H
#define MS_PROJECT_STORE_H
#include "nor_store.h"
#include "macro_model.h"
enum { MS_PROJECT_SLOTS=4, MS_PROJECT_TRACK_BYTES=388, MS_PROJECT_BYTES=MS_TRACKS*MS_PROJECT_TRACK_BYTES, MS_PROJECT_FX=10, MS_PROJECT_GLOBAL=56, MS_PROJECT_META=128+MS_MACROS*MS_MACRO_BYTES };
typedef struct {
    ms_recipe recipe;
    ms_live live;
    ms_adsr adsr;
    uint32_t direct_crc;
    uint16_t volume;
    int16_t pan;
    uint8_t configured,direct_slot,direct_choice,enabled,channel,low,high,vlow,vhigh;
    int8_t transpose,fine,fx[MS_PROJECT_FX];
    uint8_t delay,velocity,mixer_level;
    uint8_t arp[8]; /* MODE RATE OCT GATE SWING PROB HOLD ORDER */
} ms_project_track;
typedef struct {
    ms_project_track track[MS_TRACKS];
    uint8_t selected,local_all,runtime_valid,eq_on;
    int8_t eq[3];
    int16_t global[MS_PROJECT_GLOBAL];
    uint8_t macro_count,macro[MS_MACROS][MS_MACRO_BYTES];
} ms_project;
void ms_project_default(ms_project *);
void ms_project_track_default(ms_project_track *,unsigned track);
int ms_project_track_apply_prechecked(const ms_project_track *,ms_pool *,unsigned track);
int ms_project_valid(const ms_project *);
int ms_project_capture(ms_project *,const ms_pool *,const ms_catalog *,unsigned selected,unsigned local_all);
/* Validate all four tracks and macro rows before altering the pool.
 * Samples are logical references; missing or changed waves are allowed. */
int ms_project_apply(const ms_project *,ms_pool *,const ms_catalog *);
/* Four slots, two projects per redundant sector pair. No migration.
 * 1=loaded, 0=empty slot, -1=I/O error. No auto-format or writes on recall. */
int ms_project_load_slot(const ms_nor_io *,unsigned slot,ms_project *,uint32_t *seq);
int ms_project_save_slot(const ms_nor_io *,unsigned slot,const ms_project *,unsigned authorized,uint32_t *seq);
int ms_project_erase_slot(const ms_nor_io *,unsigned slot,unsigned authorized,uint32_t *seq);
int ms_project_presence(const ms_nor_io *,unsigned *mask);
/* Compatibility wrappers for portable single-slot tests, address A. */
int ms_project_load(const ms_nor_io *,ms_project *,uint32_t *seq);
int ms_project_save(const ms_nor_io *,const ms_project *,unsigned authorized,uint32_t *seq);
/* Prevalidate with immutable catalog, then apply under audio exclusion.
 * No write/catalog changes may intervene. Prepared commit does not rehash PCM. */
int ms_project_preflight(const ms_project *,const ms_pool *,const ms_catalog *);
int ms_project_apply_prechecked(const ms_project *,ms_pool *,const ms_catalog *);
/* Portable, CRC-protected files independent of physical NOR slot layout.
 * Patch contains synthesis recipe and live/ADSR settings, not routing or FX.
 * The dependency mask includes enabled oscillator references even if missing. */
enum { MS_PORTABLE_HEAD=20, MS_PORTABLE_PATCH=1, MS_PORTABLE_PROJECT=2,
       MS_PORTABLE_PATCH_BYTES=MS_PORTABLE_HEAD+MS_PROJECT_TRACK_BYTES,
       MS_PORTABLE_PROJECT_BYTES=MS_PORTABLE_HEAD+MS_PROJECT_META+MS_PROJECT_BYTES };
unsigned ms_portable_encode(uint8_t *,unsigned,const ms_project *,unsigned kind,unsigned track);
int ms_portable_decode(const uint8_t *,unsigned,unsigned kind,ms_project *,unsigned track);
#endif
