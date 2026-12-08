/* SPDX-License-Identifier: GPL-3.0-only */
#include "pcm.h"
#include <assert.h>
#include <stdio.h>
int main(void)
{
    const int16_t data[] = {0, 1000, 2000, -1000};
    ms_pcm_sample s = {data, 4, 1, 3};
    ms_pcm_voice v;
    assert(ms_pcm_start(&v, &s, 32768));
    const int32_t expect[] = {0,500,1000,1500,2000,1500,1000,1500,2000};
    for (size_t i=0; i<sizeof expect/sizeof *expect; ++i)
        assert(ms_pcm_next(&v)==expect[i]);
    assert(ms_pcm_start(&v,&s,9u*65536u));
    assert(ms_pcm_next(&v)==0);
    assert(ms_pcm_next(&v)==1000);
    assert(ms_pcm_next(&v)==2000);
    s.loop_end=0; s.loop_start=0;
    assert(ms_pcm_start(&v,&s,65536));
    for (size_t i=0;i<4;++i) assert(ms_pcm_next(&v)==data[i]);
    assert(!v.active && ms_pcm_next(&v)==0);
    s.loop_start=3; s.loop_end=2;
    assert(!ms_pcm_start(&v,&s,65536) && !v.active);
    s.loop_start=0; s.loop_end=0;
    assert(!ms_pcm_start(&v,&s,0));
    const int16_t extreme[]={-32768,32767};
    s=(ms_pcm_sample){extreme,2,0,0};
    assert(ms_pcm_start(&v,&s,32768));
    assert(ms_pcm_next(&v)==-32768);
    assert(ms_pcm_next(&v)==0);
    assert(ms_pcm_next(&v)==32767);
    assert(ms_pcm_next(&v)==32767);
    assert(!v.active);
    const int16_t a[]={32767,-32768,1000};
    const int16_t b[]={32767,-32768,-1000};
    const int16_t *sources[]={a,b};
    uint16_t gains[]={16384,16384};
    int16_t out[3]={0};
    assert(ms_freeze_mix_aligned(out,sources,gains,2,3));
    assert(out[0]==32767 && out[1]==-32768 && out[2]==0);
    gains[0]=32768;
    assert(!ms_freeze_mix_aligned(out,sources,gains,2,3));
    assert(!ms_freeze_mix_aligned(out,sources,gains,0,3));
    puts("PCM and aligned freeze tests passed");
    return 0;
}
