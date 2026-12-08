/* SPDX-License-Identifier: GPL-3.0-only */
#include "pcm_page.h"
#include "freeze.h"
#include "pool.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(void)
{
    static const int16_t a[]={1000,2000,3000,4000,5000,6000,7000,8000};
    ms_bank b={0};b.generation=1;b.slot[0]=(ms_pcm_sample){a,8,1,7};
    ms_recipe r={0};r.osc[0]=(ms_osc_recipe){1,0,32768,65536};
    ms_pcm_edit *e=&r.pcm[0];ms_pcm_edit_default(e);
    assert(ms_pcm_edit_get(e,1)==32768);
    assert(ms_pcm_edit_set(e,0,8192)&&ms_pcm_edit_set(e,1,24576));
    assert(!ms_pcm_edit_set(e,1,8192)&&ms_pcm_edit_set(e,2,MS_PCM_ONESHOT));
    ms_plan p;ms_voice v;ms_live l={32768,32768,32768,64};
    assert(ms_plan_compile(&p,&b,&r)&&p.pcm_edit_mask==1&&p.region[0].frames==4);
    assert(ms_voice_start(&v,&p,65536,32768));
    for(unsigned i=0;i<4;++i) assert(ms_voice_next(&v,&l)==(int32_t)(3000+i*1000));
    assert(!ms_voice_next(&v,&l)&&!v.active);
    assert(ms_pcm_edit_set(e,3,1)&&ms_plan_compile(&p,&b,&r)&&ms_voice_start(&v,&p,65536,32768));
    for(unsigned i=0;i<4;++i) assert(ms_voice_next(&v,&l)==(int32_t)(6000-i*1000));
    assert(!ms_voice_next(&v,&l));
    assert(ms_pcm_edit_set(e,2,MS_PCM_REGION_LOOP)&&ms_plan_compile(&p,&b,&r));
    assert(ms_voice_start(&v,&p,65536,32768));
    for(unsigned i=0;i<20;++i) assert(ms_voice_next(&v,&l)==(int32_t)(6000-(i%4)*1000));
    assert(ms_voice_start(&v,&p,UINT32_MAX,32768));
    for(unsigned i=0;i<1024;++i) ms_voice_next(&v,&l);
    ms_freeze_job job;ms_cache c;int16_t frozen[128];
    assert(ms_freeze_begin(&job,&p,frozen,128,128,0,0,0));
    int rc;do {rc=ms_freeze_step(&job,13);}while(!rc);
    assert(rc==1&&ms_freeze_finish(&job,&c));
    ms_pool pool;ms_pool_init(&pool,24,48);ms_pool_bank(&pool,&b);
    assert(ms_pool_patch(&pool,0,&r,0)&&ms_pool_patch(&pool,1,&r,&c));
    pool.part[0].live=pool.part[1].live=l;
    assert(ms_pool_note_on(&pool,0,60,127,65536)&&ms_pool_note_on(&pool,1,60,127,65536));
    int32_t x[128],y[128];ms_pool_render_track(&pool,0,x,128);ms_pool_render_track(&pool,1,y,128);
    assert(!memcmp(x,y,sizeof x));
    e->reverse=0;assert(ms_plan_compile(&p,&b,&r)&&!ms_cache_matches(&c,&p));
    e->loop=MS_PCM_BANK_LOOP;assert(ms_plan_compile(&p,&b,&r)&&p.region[0].loop_end==4);
    /* Missing oscillator source retains recipe and consumes no reader. */
    r.osc[0].gain=16384;r.osc[1]=(ms_osc_recipe){1,7,16384,65536};
    r.routes=1;r.route[0]=(ms_route){MS_SOURCE_OSC+1,MS_MOD_GAIN,0,10000};
    assert(ms_pool_patch(&pool,0,&r,0)&&pool.part[0].plan.missing_mask==2);
    assert(ms_pool_note_on(&pool,0,60,127,65536));
    ms_pool_stop_track(&pool,1);
    assert(ms_pool_readers(&pool)==1);
    ms_pool_bank(&pool,0);b.slot[7]=b.slot[0];++b.generation;ms_pool_bank(&pool,&b);
    assert(!pool.part[0].plan.missing_mask&&pool.part[0].recipe.osc[1].slot==7);
    assert(ms_pool_note_on(&pool,0,60,127,65536)&&ms_pool_readers(&pool)==2);
    ms_pool_bank(&pool,0);b.slot[0]=(ms_pcm_sample){0};b.slot[7]=(ms_pcm_sample){0};++b.generation;ms_pool_bank(&pool,&b);
    assert(pool.part[0].configured&&pool.part[0].plan.missing_mask==3);
    assert(!ms_pool_note_on(&pool,0,60,127,65536));
    assert(!ms_freeze_begin(&job,&pool.part[0].plan,frozen,128,128,0,0,0));
    assert(ms_pool_patch(&pool,0,&r,0)); /* save/edit even with empty sources */
    puts("PCM trim, direction, region loops, extreme pitch, freeze equality and missing-source recovery passed");
    return 0;
}
