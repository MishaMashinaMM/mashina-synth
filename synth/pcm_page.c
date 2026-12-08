/* SPDX-License-Identifier: GPL-3.0-only */
#include "pcm_page.h"
const ms_grain_control ms_pcm_controls[MS_KNOBS]={
    {"START",0,32767,MS_BAR_UNIPOLAR},{"END",1,32768,MS_BAR_UNIPOLAR},
    {"LOOP",0,2,MS_BAR_SELECTOR},{"DIRECTION",0,1,MS_BAR_SELECTOR}
};
const char *const ms_pcm_loop_names[3]={"BANK","ONE SHOT","REGION"};
void ms_pcm_edit_default(ms_pcm_edit *p) {*p=(ms_pcm_edit){0};}
int ms_pcm_edit_set(ms_pcm_edit *p,unsigned k,int32_t x)
{
    if(!p||k>=MS_KNOBS||x<ms_pcm_controls[k].min||x>ms_pcm_controls[k].max) return 0;
    if(k==0) {if(x>=(p->end?p->end:32768)) return 0;p->start=(uint16_t)x;}
    else if(k==1) {if(x<=p->start) return 0;p->end=(uint16_t)(x==32768?0:x);}
    else if(k==2) p->loop=(uint8_t)x;
    else p->reverse=(uint8_t)x;
    return 1;
}
int32_t ms_pcm_edit_get(const ms_pcm_edit *p,unsigned k)
{
    if(!p||k>=MS_KNOBS) return 0;
    if(k==0) return p->start;
    if(k==1) return p->end?p->end:32768;
    if(k==2) return p->loop;
    return p->reverse;
}
