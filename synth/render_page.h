/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef MS_RENDER_PAGE_H
#define MS_RENDER_PAGE_H
#include "grain_page.h"
#include "freeze_stream.h"
enum { MS_RENDER_PAGES=2 };
typedef struct {
    uint32_t duration_ms,loop_start_ms,crossfade_ms;
    uint8_t destination,quality,loop,pcm8;
} ms_render_settings;
extern const ms_grain_control ms_render_controls[MS_RENDER_PAGES][MS_KNOBS];
extern const unsigned ms_render_rates[3];
void ms_render_default(ms_render_settings *);
int ms_render_set(ms_render_settings *,unsigned page,unsigned knob,int32_t);
int32_t ms_render_get(const ms_render_settings *,unsigned page,unsigned knob);
int ms_render_build(const ms_render_settings *,ms_render_spec *);
#endif
