/* SPDX-License-Identifier: GPL-3.0-only */
#include "engine.h"
#include <assert.h>
#include <stdio.h>
static ms_bank reference,mixed;
static int16_t pcm16[4][1024];
static uint8_t pcm8[4][1024];
static const ms_live live={32768,32768,32768,512};
static void compare(const ms_recipe *r,uint32_t pitch)
{
    ms_plan a,b;ms_voice x,y;
    assert(ms_plan_compile(&a,&reference,r)&&ms_plan_compile(&b,&mixed,r));
    assert(a.count==b.count&&a.count>0&&!a.mismatch_mask&&!b.mismatch_mask);
    assert(ms_voice_start(&x,&a,pitch,30000)&&ms_voice_start(&y,&b,pitch,30000));
    unsigned nonzero=0;
    for(unsigned f=0;f<4096;++f){
        int32_t p=ms_voice_next(&x,&live),q=ms_voice_next(&y,&live);
        assert(p==q);nonzero+=p!=0;
    }
    assert(nonzero>0);
}
int main(void)
{
    reference.generation=mixed.generation=1;
    for(unsigned k=0;k<4;++k){
        for(unsigned i=0;i<1024;++i){
            unsigned u=(i*(17u+2u*k)+i/13u+31u*k)&255u;
            pcm8[k][i]=(uint8_t)u;
            pcm16[k][i]=(int16_t)((u<128?(int)u:(int)u-256)*256);
        }
        reference.slot[k]=(ms_pcm_sample){pcm16[k],1024,64,960,0};
        mixed.slot[k]=(k%2==0)?(ms_pcm_sample){pcm8[k],1024,64,960,1}:reference.slot[k];
        reference.sample_rate[k]=mixed.sample_rate[k]=(uint16_t)(k%2?44100:22050);
    }
    for(unsigned mode=MS_MODE_PCM;mode<=MS_MODE_GRAIN;++mode){
        ms_recipe r={0};r.osc[0]=(ms_osc_recipe){1,0,24576,65536};
        r.wave[0]=(ms_wave){64,8,12000,(uint8_t)mode,6};
        r.pcm[0]=(ms_pcm_edit){4096,28672,MS_PCM_REGION_LOOP,0};
        r.grain[0]=(ms_grain){12000,16000,24000,8192,14000,500,7,MS_GRAIN_SOFT};
        r.lfo[0]=(ms_lfo){0x1234567,MS_TRI};
        r.routes=2;
        r.route[0]=(ms_route){0,MS_MOD_RATE,0,6000};
        r.route[1]=(ms_route){0,mode==MS_MODE_PCM?MS_MOD_GAIN:MS_MOD_SCAN,0,4000};
        compare(&r,65536);compare(&r,87482);
        if(mode==MS_MODE_PCM){r.pcm[0].reverse=1;compare(&r,87482);}
    }
    ms_voice x,y;
    assert(ms_voice_start_sample(&x,&reference.slot[0],22050,87482,32768));
    assert(ms_voice_start_sample(&y,&mixed.slot[0],22050,87482,32768));
    for(unsigned i=0;i<4096;++i)assert(ms_voice_next(&x,&live)==ms_voice_next(&y,&live));
    for(unsigned mode=MS_PAIR_ADD;mode<=MS_PAIR_XFADE;++mode){
        ms_recipe r={0};r.interaction=MS_PAIRS;r.fold=8000;
        r.filter=(ms_synth_filter){12000,5000,2000,MS_FILTER_LP};
        for(unsigned k=0;k<4;++k)r.osc[k]=(ms_osc_recipe){1,(uint8_t)k,12000,65536};
        r.wave[1]=(ms_wave){32,8,10000,MS_MODE_TABLE,6};
        r.wave[2].mode=MS_MODE_GRAIN;
        r.grain[2]=(ms_grain){14000,9000,24000,8000,12000,300,7,MS_GRAIN_TRI};
        r.pair[0]=(ms_pair){18000,22000,(uint8_t)mode};
        r.pair[1]=(ms_pair){18000,22000,(uint8_t)mode};
        r.routes=2;
        r.route[0]=(ms_route){MS_SOURCE_OSC,MS_MOD_PHASE,1,4000};
        r.route[1]=(ms_route){MS_SOURCE_OSC+1,MS_MOD_SCAN,2,3000};
        compare(&r,87482);
    }
    puts("PCM8/16 equivalence: trimmed/reverse PCM, TABLE, GRAIN, DIRECT, all pair modes, modulation, fold and filter passed");
    return 0;
}
