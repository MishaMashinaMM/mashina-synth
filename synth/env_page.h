/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef MS_ENV_PAGE_H
#define MS_ENV_PAGE_H
#include "grain_page.h"
/* Same four-column presentation for ENV 1..4. Times edited in ms, stored
 * in frames. END shown as percent; integer Q15 control model. */
extern const ms_grain_control ms_env_controls[MS_KNOBS];
void ms_env_default(ms_mod_env *);
int ms_env_set(ms_mod_env *,unsigned knob,int32_t value);
int32_t ms_env_get(const ms_mod_env *,unsigned knob);
#endif
