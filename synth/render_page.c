/* SPDX-License-Identifier: GPL-3.0-only */
#include "render_page.h"
const unsigned ms_render_rates[3]={11025,22050,44100};
const ms_grain_control ms_render_controls[MS_RENDER_PAGES][MS_KNOBS]={
    {{"DEST",1,64,MS_BAR_SELECTOR},{"LENGTH",1,10000,MS_BAR_UNIPOLAR},
     {"RATE",0,2,MS_BAR_SELECTOR},{"LOOP",0,1,MS_BAR_TOGGLE}},
    {{"LOOP START",0,9999,MS_BAR_UNIPOLAR},{"XFADE",0,1000,MS_BAR_UNIPOLAR},
     {"FORMAT",0,1,MS_BAR_SELECTOR},{"",0,0,MS_BAR_TEXT}}
};
void ms_render_default(ms_render_settings *s)
{
    *s=(ms_render_settings){500,100,20,0,1,1};
}
int ms_render_build(const ms_render_settings *s,ms_render_spec *r)
{
    if(!s||!r||s->quality>2||s->destination>=MS_SAMPLE_SLOTS||
       !s->duration_ms||s->duration_ms>10000||s->crossfade_ms>1000||s->loop>1||s->pcm8>1) return 0;
    unsigned hz=ms_render_rates[s->quality];
    ms_render_spec a={(s->duration_ms*hz+500)/1000,0,0,s->loop,(uint16_t)hz,s->pcm8};
    if(s->loop) {
        if(s->loop_start_ms>=s->duration_ms) return 0;
        a.loop_start=(s->loop_start_ms*hz+500)/1000;
        a.crossfade=(s->crossfade_ms*hz+500)/1000;
    }
    if(!ms_render_spec_valid(&a)) return 0;
    *r=a;return 1;
}
int ms_render_set(ms_render_settings *s,unsigned p,unsigned k,int32_t value)
{
    if(!s||p>=MS_RENDER_PAGES||k>=MS_KNOBS||(p==1&&k>=3)||
       value<ms_render_controls[p][k].min||value>ms_render_controls[p][k].max) return 0;
    ms_render_settings a=*s;
    if(!p) {
        if(!k)a.destination=(uint8_t)(value-1);
        else if(k==1)a.duration_ms=(uint32_t)value;
        else if(k==2)a.quality=(uint8_t)value;
        else a.loop=(uint8_t)value;
    } else if(!k)a.loop_start_ms=(uint32_t)value;
    else if(k==1)a.crossfade_ms=(uint32_t)value;
    else a.pcm8=(uint8_t)value;
    /* Adjust dependent bounds when duration/start changes. Keep loop settings
     * when toggled off, so toggling back restores the previous settings. */
    if(!p&&k==1&&a.loop_start_ms>=a.duration_ms)a.loop_start_ms=a.duration_ms-1;
    if(a.loop_start_ms>=a.duration_ms)return 0;
    if((!p&&k==1)||(p==1&&k==0)) {
        uint32_t max=(a.duration_ms-a.loop_start_ms-1)/2;
        if(a.crossfade_ms>max)a.crossfade_ms=max;
    }
    ms_render_spec r;
    if(!ms_render_build(&a,&r))return 0;
    *s=a;return 1;
}
int32_t ms_render_get(const ms_render_settings *s,unsigned p,unsigned k)
{
    if(!s||p>=MS_RENDER_PAGES||k>=MS_KNOBS)return 0;
    if(!p)return !k?s->destination+1:k==1?(int32_t)s->duration_ms:k==2?s->quality:s->loop;
    return !k?(int32_t)s->loop_start_ms:k==1?(int32_t)s->crossfade_ms:k==2?s->pcm8:0;
}
