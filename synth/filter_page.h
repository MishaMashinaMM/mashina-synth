/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef MS_FILTER_PAGE_H
#define MS_FILTER_PAGE_H
#include "grain_page.h"
extern const ms_grain_control ms_filter_controls[MS_KNOBS];
extern const char *const ms_filter_names[5];
void ms_filter_default(ms_synth_filter *);
int ms_filter_set(ms_synth_filter *,unsigned knob,int32_t value);
int32_t ms_filter_get(const ms_synth_filter *,unsigned knob);
#endif
