/* SPDX-License-Identifier: GPL-3.0-only */
#include "render_page.h"
#include <assert.h>
#include <stdio.h>
int main(void)
{
    ms_render_settings s;ms_render_default(&s);
    ms_render_spec r;assert(ms_render_build(&s,&r)&&r.frames==11025&&r.loop_start==2205&&r.crossfade==441);
    assert(ms_render_set(&s,0,0,64)&&s.destination==63);
    assert(ms_render_set(&s,0,2,0)&&ms_render_build(&s,&r)&&r.frames==5513&&r.sample_rate==11025);
    assert(ms_render_set(&s,0,3,0)&&ms_render_build(&s,&r)&&!r.loop&&!r.loop_start&&!r.crossfade);
    assert(ms_render_set(&s,0,3,1)&&ms_render_get(&s,1,0)==100);
    assert(ms_render_set(&s,0,1,10)&&ms_render_build(&s,&r)&&r.loop_start<r.frames&&!r.crossfade);
    assert(!ms_render_set(&s,1,1,1000)&&!ms_render_set(&s,0,0,65));
    puts("FREEZE rate, destination, duration, sustain loop and crossfade controls passed");
    return 0;
}
