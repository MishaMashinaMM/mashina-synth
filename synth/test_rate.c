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
    for(unsigned sh=0;sh<=2;++sh) {
        b.rate_shift[63]=(uint8_t)sh;
        assert(ms_plan_compile(&p,&b,&r)&&ms_voice_start(&v,&p,65536,32768));
        assert(v.osc[0].step_q16==(65536u>>sh));
        for(unsigned i=0;i<(1u<<sh);++i)assert(ms_voice_next(&v,&l)==(int32_t)(4000u*i>>sh));
        assert(ms_voice_next(&v,&l)==4000);
    }
    r.wave[0]=(ms_wave){0,1,0,MS_MODE_TABLE,4};
    assert(ms_plan_compile(&p,&b,&r)&&ms_voice_start(&v,&p,65536,32768));
    assert(v.osc[0].step_q16==65536); /* cycle pitch independent of original sample rate */
    r.wave[0].mode=MS_MODE_GRAIN;r.grain[0].log2_size=6;
    assert(ms_plan_compile(&p,&b,&r)&&ms_voice_start(&v,&p,65536,32768));
    assert(v.osc[0].step_q16==16384);
    puts("Native mixed-rate PCM and grain pitch, independent wavetable pitch, highest sample address passed");
    return 0;
}
