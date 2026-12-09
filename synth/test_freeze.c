/* SPDX-License-Identifier: GPL-3.0-only */
#include "freeze.h"
#include "pool.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(void)
{
    static const int16_t a[]={0,10000,20000,-20000,8000,-10000};
    static const int16_t b[]={-22000,18000,14000,-16000};
    ms_bank bank={0}; bank.generation=1;
    bank.slot[0]=(ms_pcm_sample){a,6,1,6}; bank.slot[7]=(ms_pcm_sample){b,4,0,4};
    ms_recipe r={0};
    r.osc[0]=(ms_osc_recipe){1,0,16384,65536};
    r.osc[3]=(ms_osc_recipe){1,7,16384,98304};
    r.fold=10000; r.routes=3;
    r.lfo[0]=(ms_lfo){UINT32_C(1)<<28,MS_TRI};
    r.lfo[1]=(ms_lfo){UINT32_C(1)<<27,MS_SAW};
    r.route[0]=(ms_route){0,MS_MOD_GAIN,3,12000};
    r.route[1]=(ms_route){1,MS_MOD_RATE,0,10000};
    r.route[2]=(ms_route){0,MS_MOD_FOLD,0,6000};
    ms_plan p; assert(ms_plan_compile(&p,&bank,&r));
    ms_freeze_job j; ms_cache cache={0}; int16_t data[128],other[128];
    assert(!ms_freeze_root(&cache,&p,data,128));
    assert(ms_freeze_begin(&j,&p,data,128,128,0,0,0));
    assert(ms_freeze_step(&j,7)==0 && j.done==7);
    assert(!ms_freeze_finish(&j,&cache) && !cache.valid);
    while(!ms_freeze_step(&j,11)) {}
    assert(ms_freeze_finish(&j,&cache) && ms_cache_matches(&cache,&p));
    ms_voice v,w;
    assert(ms_voice_start(&v,&p,65536,32768));
    assert(ms_voice_start_frozen(&w,&p,&cache,65536,32768));
    ms_live l={32768,32768,32768,32};
    for(unsigned i=0;i<128;++i) {
        if(i==40) { l.cutoff=8000; l.level=23000; }
        assert(ms_voice_next(&v,&l)==ms_voice_next(&w,&l));
    }
    ms_pool pool; ms_pool_init(&pool,16,16); ms_pool_bank(&pool,&bank);
    assert(ms_pool_patch(&pool,0,&r,0) && ms_pool_patch(&pool,1,&r,&cache));
    pool.part[0].live=pool.part[1].live=l;
    assert(ms_pool_note_on(&pool,0,60,127,65536) && ms_pool_note_on(&pool,1,60,127,65536));
    assert(ms_pool_readers(&pool)==3);
    int32_t x[128],y[128];
    ms_pool_render_track(&pool,0,x,128); ms_pool_render_track(&pool,1,y,128);
    assert(!memcmp(x,y,sizeof x));
    ms_pool_panic(&pool);
    assert(ms_freeze_begin(&j,&p,other,128,128,1,32,16));
    assert(ms_freeze_step(&j,128)==0 && j.faded==0);
    assert(ms_freeze_step(&j,16)==1);
    assert(ms_freeze_finish(&j,&cache) && cache.sample.loop_start==48 && cache.sample.loop_end==128);
    assert(other[127]==data[47]);
    assert(ms_freeze_begin(&j,&p,other,128,128,0,0,0));
    ++bank.generation;
    assert(ms_freeze_step(&j,1)==-1 && !ms_freeze_finish(&j,&cache) && !ms_cache_matches(&cache,&p));
    assert(ms_plan_compile(&p,&bank,&r));
    r.route[0].osc=2; assert(ms_plan_compile(&p,&bank,&r)&&!(p.route_mask&1u));
    r.route[0].osc=4; assert(!ms_plan_compile(&p,&bank,&r));
    puts("Modulated multi-source freeze, incremental rendering, shared pool equality, loop blend and stale-bank rejection passed");
    return 0;
}
