/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef MS_CONTROL_PAGES_H
#define MS_CONTROL_PAGES_H
#include "pool.h"
#include "env_page.h"
#include "macro_model.h"
enum { MS_UI_NONE, MS_UI_SEL, MS_UI_ENV, MS_UI_LFO, MS_UI_HOME, MS_UI_EDIT, MS_UI_GLO, MS_UI_SAVE, MS_UI_ARP };
enum { MS_EDIT_PATCH=4, MS_EDIT_TARGETS=5 };
typedef struct {uint8_t page[5],route[MS_TRACKS],edit_target[MS_TRACKS],edit_page[MS_TRACKS][MS_EDIT_TARGETS];} ms_control_pages;
typedef struct {const char *label,*unit,*named;int32_t value,min,max;uint8_t kind,active;} ms_control_cell;
unsigned ms_control_rate_centi_hz(unsigned position);
unsigned ms_control_count(unsigned section);
unsigned ms_edit_count(const ms_pool *,unsigned track,unsigned target);
const char *ms_edit_title(const ms_pool *,unsigned track,unsigned target,unsigned page);
const char *ms_control_title(unsigned section,unsigned page);
int ms_control_get(const ms_pool *,unsigned track,unsigned section,unsigned page,unsigned route,unsigned knob,ms_control_cell *);
/* 0..1000 over reachable choices; -1 for a fixed/unavailable control. */
int32_t ms_control_ratio(const ms_pool *,unsigned track,unsigned section,unsigned page,unsigned route,unsigned knob);
int ms_control_turn(ms_pool *,unsigned track,unsigned section,unsigned page,unsigned route,unsigned knob,int32_t delta);
/* Continuous macro target mapping, independent of navigation. */
int ms_macro_control_get(const ms_pool *,unsigned t,unsigned type,unsigned id,ms_control_cell *);
int ms_macro_control_set(ms_pool *,unsigned t,unsigned type,unsigned id,unsigned normalized);
#endif
