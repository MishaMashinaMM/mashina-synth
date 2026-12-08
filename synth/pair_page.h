/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef MS_PAIR_PAGE_H
#define MS_PAIR_PAGE_H
#include "grain_page.h"
enum { MS_PAIR_PAGES=2 };
extern const ms_grain_control ms_pair_controls[MS_PAIR_PAGES][MS_KNOBS];
extern const char *const ms_pair_names[5];
void ms_pair_default(ms_recipe *);
int ms_pair_set(ms_recipe *,unsigned page,unsigned knob,int32_t value);
int32_t ms_pair_get(const ms_recipe *,unsigned page,unsigned knob);
#endif
