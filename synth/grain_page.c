/* SPDX-License-Identifier: GPL-3.0-only */
#include "grain_page.h"
const ms_grain_control ms_grain_controls[MS_GRAIN_PAGES][MS_KNOBS]={
    {{"SIZE",6,12,MS_BAR_SELECTOR},{"POSITION",0,32768,MS_BAR_UNIPOLAR},{"SPREAD",0,32768,MS_BAR_UNIPOLAR},{"SCAN",-32768,32767,MS_BAR_BIPOLAR}},
    {{"DENSITY",0,32768,MS_BAR_UNIPOLAR},{"PITCH JIT",0,16384,MS_BAR_UNIPOLAR},{"REVERSE",0,32768,MS_BAR_UNIPOLAR},{"WINDOW",0,1,MS_BAR_SELECTOR}}
};
void ms_grain_default(ms_grain *g)
{
    *g=(ms_grain){0}; g->log2_size=10; g->density=32768;
}
int ms_grain_set(ms_grain *g,unsigned p,unsigned k,int32_t x)
{
    if(!g||p>=MS_GRAIN_PAGES||k>=MS_KNOBS||x<ms_grain_controls[p][k].min||x>ms_grain_controls[p][k].max) return 0;
    switch(p*4u+k) {
    case 0:g->log2_size=(uint8_t)x;break;
    case 1:g->position=(uint16_t)x;break;
    case 2:g->spread=(uint16_t)x;break;
    case 3:g->scan=(int16_t)x;break;
    case 4:g->density=(uint16_t)x;break;
    case 5:g->pitch_jitter=(uint16_t)x;break;
    case 6:g->reverse=(uint16_t)x;break;
    case 7:g->window=(uint8_t)x;break;
    }
    return 1;
}
int32_t ms_grain_get(const ms_grain *g,unsigned p,unsigned k)
{
    if(!g||p>=MS_GRAIN_PAGES||k>=MS_KNOBS) return 0;
    switch(p*4u+k) {
    case 0:return g->log2_size;
    case 1:return g->position;
    case 2:return g->spread;
    case 3:return g->scan;
    case 4:return g->density;
    case 5:return g->pitch_jitter;
    case 6:return g->reverse;
    default:return g->window;
    }
}
