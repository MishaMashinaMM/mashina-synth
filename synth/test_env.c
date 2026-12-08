/* SPDX-License-Identifier: GPL-3.0-only */
#include "env_page.h"
#include "freeze.h"
#include "pool.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(void)
{
    static const int16_t a[]={16000,16000};
    ms_bank b={0}; b.generation=1; b.slot[0]=(ms_pcm_sample){a,2,0,2};
    ms_recipe r={0};r.osc[0]=(ms_osc_recipe){1,0,0,65536};
    r.routes=4;
    for(unsigned k=0;k<MS_ENVS;++k) {
        ms_env_default(&r.env[k]);
        assert(ms_env_set(&r.env[k],0,1)&&ms_env_get(&r.env[k],0)==1);
        assert(!ms_env_set(&r.env[k],1,10001));
        r.env[k]=(ms_mod_env){4,3,8,8192};
        r.route[k]=(ms_route){MS_SOURCE_ENV+k,MS_MOD_GAIN,0,8192};
    }
    ms_plan p;assert(ms_plan_compile(&p,&b,&r)&&p.env_mask==15);
    assert(ms_mod_env_value(&p,0,0)==0);
    assert(ms_mod_env_value(&p,0,2)==16384);
    assert(ms_mod_env_value(&p,0,4)==32768);
    assert(ms_mod_env_value(&p,0,6)==32768);
    assert(ms_mod_env_value(&p,0,11)==20480);
    assert(ms_mod_env_value(&p,0,15)==8192);
    assert(ms_mod_env_value(&p,0,UINT32_MAX)==8192);
    ms_voice v;ms_live l={32768,32768,32768,64};
    assert(ms_voice_start(&v,&p,65536,32768));
    int16_t expected[128];
    for(unsigned i=0;i<128;++i) expected[i]=(int16_t)ms_voice_next(&v,&l);
    assert(expected[0]==0&&expected[4]==16000&&expected[15]==4000);
    ms_freeze_job j; ms_cache c;int16_t frozen[128];
    assert(ms_freeze_begin(&j,&p,frozen,128,128,0,0,0));
    int rc;do {rc=ms_freeze_step(&j,13);}while(!rc);
    assert(rc==1&&ms_freeze_finish(&j,&c)&&!memcmp(expected,frozen,sizeof expected));
    ms_pool pool;ms_pool_init(&pool,24,48);ms_pool_bank(&pool,&b);
    assert(ms_pool_patch(&pool,0,&r,0)&&ms_pool_patch(&pool,1,&r,&c));
    pool.part[0].live=pool.part[1].live=l;
    assert(ms_pool_note_on(&pool,0,60,127,65536)&&ms_pool_note_on(&pool,1,60,127,65536));
    int32_t x[128],y[128];ms_pool_render_track(&pool,0,x,128);ms_pool_render_track(&pool,1,y,128);
    assert(!memcmp(x,y,sizeof x));
    r.env[0].hold=0;assert(ms_plan_compile(&p,&b,&r)&&!ms_cache_matches(&c,&p));
    r.env[0]=(ms_mod_env){0,0,0,32768};assert(ms_plan_compile(&p,&b,&r));
    assert(ms_mod_env_value(&p,0,0)==32768);
    r.env[0]=(ms_mod_env){MS_ENV_MAX_FRAMES,MS_ENV_MAX_FRAMES,MS_ENV_MAX_FRAMES,0};
    assert(ms_plan_compile(&p,&b,&r));
    assert(ms_mod_env_value(&p,0,MS_ENV_MAX_FRAMES-1)<32768);
    assert(ms_mod_env_value(&p,0,MS_ENV_MAX_FRAMES)==32768);
    assert(ms_mod_env_value(&p,0,3u*MS_ENV_MAX_FRAMES)==0);
    r.env[0].attack++;assert(!ms_plan_compile(&p,&b,&r));
    puts("Four timed modulation envelopes, exact stages, page controls, long durations and shared frozen equality passed");
    return 0;
}
