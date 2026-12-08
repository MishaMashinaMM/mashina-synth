/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef MS_GRAIN_PAGE_H
#define MS_GRAIN_PAGE_H
#include "engine.h"
/* Four controls per page; row-major K1 K2 / K3 K4. This is a portable
 * parameter model, not the inherited FM1 screen renderer. */
enum { MS_GRAIN_PAGES=2, MS_KNOBS=4 };
typedef struct { const char *label; int32_t min,max; } ms_grain_control;
extern const ms_grain_control ms_grain_controls[MS_GRAIN_PAGES][MS_KNOBS];
void ms_grain_default(ms_grain *);
int ms_grain_set(ms_grain *,unsigned page,unsigned knob,int32_t value);
int32_t ms_grain_get(const ms_grain *,unsigned page,unsigned knob);
#endif
