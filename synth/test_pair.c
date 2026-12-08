/* SPDX-License-Identifier: GPL-3.0-only */
#include "pair_page.h"
#include "freeze.h"
#include "pool.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(void)
{
    assert(ms_pair_mix(MS_PAIR_ADD,8000,16000,32768)==24000);
    assert(ms_pair_mix(MS_PAIR_DIFF,8000,16000,32768)==-8000);
    assert(ms_pair_mix(MS_PAIR_RING,16384,16384,32768)==8192);
    assert(ms_pair_mix(MS_PAIR_AM,16000,-32768,32768)==0);
    assert(ms_pair_mix(MS_PAIR_AM,16000,0,32768)==8000);
    assert(ms_pair_mix(MS_PAIR_XFADE,-16000,16000,16384)==0);
    for(unsigned m=0;m<=MS_PAIR_XFADE;++m) {
        assert(ms_pair_mix(m,-32768,-32768,0)==-32768);
        for(unsigned v=0;v<=32768;v+=128) {
            int32_t y=ms_pair_mix(m,-32768,-32768,v);
            assert(y>=-32768&&y<=32767);
        }
    }
    static const int16_t a[]={16000,-8000,12000,-24000};
    static const int16_t b[]={8000,12000,-16000,22000};
    ms_bank bank={0};bank.generation=1;
    bank.slot[0]=(ms_pcm_sample){a,4,0,4};
    bank.slot[1]=(ms_pcm_sample){b,4,0,4};
    ms_recipe r={0};ms_pair_default(&r);
    for(unsigned i=0;i<4;++i) r.osc[i]=(ms_osc_recipe){1,i&1u,32768,65536};
    assert(ms_pair_set(&r,0,0,MS_PAIR_RING)&&ms_pair_set(&r,0,2,MS_PAIR_XFADE));
    assert(ms_pair_set(&r,0,3,16384)&&ms_pair_get(&r,0,2)==MS_PAIR_XFADE);
    assert(!ms_pair_set(&r,0,0,5)&&!ms_pair_set(&r,1,3,0));
    ms_plan p;assert(ms_plan_compile(&p,&bank,&r)&&p.count==4&&p.osc_mask==15);
    ms_voice v,w;ms_live l={32768,32768,32768,64};
    assert(ms_voice_start(&v,&p,65536,32768));
    assert(ms_voice_next(&v,&l)==(16000*8000/32768)/2+6000);
    /* Modulate crossfade and pair gain independently. */
    r.routes=2;r.lfo[0]=(ms_lfo){1u<<25,MS_TRI};
    r.env[0]=(ms_mod_env){8,16,64,8192};
    r.route[0]=(ms_route){0,MS_MOD_PAIR_AMOUNT,1,12000};
    r.route[1]=(ms_route){MS_SOURCE_ENV,MS_MOD_PAIR_LEVEL,0,8000};
    assert(ms_plan_compile(&p,&bank,&r));
    ms_cache c;ms_freeze_job j;int16_t frozen[1024];
    assert(ms_freeze_begin(&j,&p,frozen,1024,1024,0,0,0));
    int rc;do{rc=ms_freeze_step(&j,73);}while(!rc);
    assert(rc==1&&ms_freeze_finish(&j,&c));
    assert(ms_voice_start(&v,&p,65536,32768)&&ms_voice_start_frozen(&w,&p,&c,65536,32768));
    for(unsigned i=0;i<1024;++i) assert(ms_voice_next(&v,&l)==ms_voice_next(&w,&l));
    ms_pool pool;ms_pool_init(&pool,24,48);ms_pool_bank(&pool,&bank);
    assert(ms_pool_patch(&pool,0,&r,0)&&ms_pool_patch(&pool,1,&r,&c));
    pool.part[0].live=pool.part[1].live=l;
    assert(ms_pool_note_on(&pool,0,60,127,65536)&&ms_pool_note_on(&pool,1,60,127,65536));
    assert(ms_pool_readers(&pool)==5);
    int32_t x[128],y[128];
    for(unsigned i=0;i<8;++i){
        ms_pool_render_track(&pool,0,x,128);ms_pool_render_track(&pool,1,y,128);
        assert(!memcmp(x,y,sizeof x));
    }
    r.pair[1].amount=0;assert(ms_plan_compile(&p,&bank,&r)&&!ms_cache_matches(&c,&p));
    r.routes=0;r.osc[0].enabled=0;r.osc[3].enabled=0;
    assert(ms_plan_compile(&p,&bank,&r)&&p.osc_mask==6);
    assert(ms_voice_start(&v,&p,65536,32768));
    /* A single enabled oscillator bypasses pair interaction. */
    assert(ms_voice_next(&v,&l)==12000);
    r.routes=1;r.route[0]=(ms_route){0,MS_MOD_PAIR_LEVEL,2,100};
    assert(!ms_plan_compile(&p,&bank,&r));
    printf("Fixed oscillator pairs: 5 modes, independent modulation, sparse routing and freeze equality passed; pair recipe %zu B, mod state %zu B\n",sizeof r.pair,sizeof(ms_mod_state));
    return 0;
}
