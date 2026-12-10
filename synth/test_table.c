/* SPDX-License-Identifier: GPL-3.0-only */
#include "freeze.h"
#include "pool.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(void)
{
    int16_t src[48];
    for(unsigned i=0;i<16;++i) {
        src[i]=(int16_t)((int)i*3000-24000);
        src[16+i]=(int16_t)(24000-(int)i*3000);
        src[32+i]=(int16_t)(i<8?12000:-12000);
    }
    ms_bank b={0}; b.generation=1;
    b.slot[0]=(ms_pcm_sample){src,48,0,0};
    ms_recipe r={0};
    r.osc[0]=(ms_osc_recipe){1,0,32768,65536};
    r.wave[0]=(ms_wave){0,3,0,MS_MODE_TABLE,4};
    ms_plan p; ms_voice v; ms_live l={32768,32768,32768,64};
    assert(ms_plan_compile(&p,&b,&r));
    assert(ms_voice_start(&v,&p,65536,32768));
    assert(ms_voice_next(&v,&l)==-24000);
    for(unsigned i=0;i<1000;++i) ms_voice_next(&v,&l);
    assert(v.active);
    r.wave[0].scan=16384;
    assert(ms_plan_compile(&p,&b,&r) && ms_voice_start(&v,&p,65536,32768));
    assert(ms_voice_next(&v,&l)==24000);
    r.wave[0].scan=8192;
    assert(ms_plan_compile(&p,&b,&r) && ms_voice_start(&v,&p,65536,32768));
    assert(ms_voice_next(&v,&l)==0);
    r.wave[0].first=1; assert(ms_plan_compile(&p,&b,&r)&&p.mismatch_mask==1&&!p.wave_mask); r.wave[0].first=0;
    /* Mixed PCM and table, plus audio-rate phase and rate modulation.
     * A silent-output oscillator is still a modulation source. */
    r.osc[3]=(ms_osc_recipe){1,0,0,131072};
    r.wave[3]=(ms_wave){32,1,0,MS_MODE_TABLE,4};
    r.routes=3; r.lfo[0]=(ms_lfo){UINT32_C(1)<<27,MS_TRI};
    r.route[0]=(ms_route){0,MS_MOD_SCAN,0,12000};
    r.route[1]=(ms_route){MS_SOURCE_OSC+3,MS_MOD_PHASE,0,16000};
    r.route[2]=(ms_route){MS_SOURCE_OSC,MS_MOD_RATE,3,12000};
    assert(ms_plan_compile(&p,&b,&r) && p.wave_mask==9 && p.audio_mask==9);
    ms_freeze_job j; ms_cache c; int16_t out[512];
    assert(ms_freeze_begin(&j,&p,out,512,512,0,0,0));
    while(ms_freeze_step(&j,17)==0) {}
    assert(ms_freeze_finish(&j,&c));
    assert(ms_voice_start(&v,&p,65536,32768));
    ms_voice w; assert(ms_voice_start_frozen(&w,&p,&c,65536,32768));
    for(unsigned i=0;i<512;++i) assert(ms_voice_next(&v,&l)==ms_voice_next(&w,&l));
    ms_pool pool; ms_pool_init(&pool,16,16); ms_pool_bank(&pool,&b);
    assert(ms_pool_patch(&pool,0,&r,0) && ms_pool_patch(&pool,1,&r,&c));
    pool.part[0].live=pool.part[1].live=l;
    assert(ms_pool_note_on(&pool,0,60,127,65536) && ms_pool_note_on(&pool,1,60,127,65536));
    assert(ms_pool_readers(&pool)==3);
    int32_t a[512],d[512];
    ms_pool_render_track(&pool,0,a,512); ms_pool_render_track(&pool,1,d,512);
    assert(!memcmp(a,d,sizeof a));
    /* Confirm the interactions actually alter the waveform. */
    r.routes=0; assert(ms_plan_compile(&p,&b,&r));
    assert(!ms_cache_matches(&c,&p));
    assert(ms_voice_start(&v,&p,65536,32768));
    unsigned different=0;
    for(unsigned i=0;i<512;++i) different+=ms_voice_next(&v,&l)!=out[i];
    assert(different>100);
    r.routes=1; r.route[0]=(ms_route){MS_SOURCE_OSC+1,MS_MOD_GAIN,0,1};
    assert(ms_plan_compile(&p,&b,&r)&&!p.route_mask);
    r.route[0].source=MS_SOURCES;assert(!ms_plan_compile(&p,&b,&r));
    r.route[0]=(ms_route){0,MS_MOD_PHASE,3,1}; r.wave[3].mode=MS_MODE_PCM;
    assert(ms_plan_compile(&p,&b,&r)&&!p.route_mask);
    puts("Wavetable scan, interpolation, audio-rate FM/PM, freeze equivalence and invalidation passed");
    return 0;
}
