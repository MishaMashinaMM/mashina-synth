/* SPDX-License-Identifier: GPL-3.0-only */
#include "engine.h"
#include "pool.h"
#include <assert.h>
#include <stdio.h>
int main(void)
{
    static int16_t a[16]={0,4000,8000,12000};
    ms_bank b={0};b.generation=1;b.slot[63]=(ms_pcm_sample){a,16,0,16};
    ms_recipe r={0};r.osc[0]=(ms_osc_recipe){1,63,32768,65536};
    ms_plan p;ms_voice v;ms_live l={32768,32768,32768,64};
    const unsigned rates[]={8000,11025,12000,16000,22050,24000,32000,40000,44100};
    for(unsigned k=0;k<sizeof rates/sizeof rates[0];++k) {
        unsigned hz=rates[k];b.sample_rate[63]=(uint16_t)hz;
        assert(ms_plan_compile(&p,&b,&r)&&ms_voice_start(&v,&p,65536,32768));
        uint32_t step=65536u*hz/MS_AUDIO_RATE;
        assert(v.osc[0].step_q16==step);
        assert(ms_voice_next(&v,&l)==0);
        assert(ms_voice_next(&v,&l)==(int32_t)(4000u*step/65536u));
    }
    b.sample_rate[63]=7999;assert(!ms_plan_compile(&p,&b,&r));
    b.sample_rate[63]=44101;assert(!ms_plan_compile(&p,&b,&r));
    b.sample_rate[63]=16000;
    r.wave[0]=(ms_wave){0,1,0,MS_MODE_TABLE,4};
    assert(ms_plan_compile(&p,&b,&r)&&ms_voice_start(&v,&p,65536,32768));
    assert(v.osc[0].step_q16==65536);
    r.wave[0].mode=MS_MODE_GRAIN;r.grain[0].log2_size=6;
    assert(ms_plan_compile(&p,&b,&r)&&ms_voice_start(&v,&p,65536,32768));
    assert(v.osc[0].step_q16==65536u*16000/MS_AUDIO_RATE);
    puts("Arbitrary 8-44.1 kHz PCM/grain rates, invalid rates, independent table pitch passed");
    return 0;
}
