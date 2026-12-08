/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef MS_PCM_PAGE_H
#define MS_PCM_PAGE_H
#include "grain_page.h"
extern const ms_grain_control ms_pcm_controls[MS_KNOBS];
extern const char *const ms_pcm_loop_names[3];
void ms_pcm_edit_default(ms_pcm_edit *);
int ms_pcm_edit_set(ms_pcm_edit *,unsigned knob,int32_t);
int32_t ms_pcm_edit_get(const ms_pcm_edit *,unsigned knob);
#endif
