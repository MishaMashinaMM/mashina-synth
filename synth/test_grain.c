/* SPDX-License-Identifier: GPL-3.0-only */
#include "grain_page.h"
#include "freeze.h"
#include "pool.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(void)
{
    int16_t a[257]; for(unsigned i=0;i<257;++i) a[i]=(int16_t)((int)i*200-25000);
    ms_bank b={0}; b.generation=1; b.slot[0]=(ms_pcm_sample){a,257,0,0};
    ms_recipe r={0}; r.osc[0]=(ms_osc_recipe){1,0,32768,65536};
    r.wave[0].mode=MS_MODE_GRAIN;
    ms_grain *g=&r.grain[0]; ms_grain_default(g);
    assert(ms_grain_set(g,0,0,6)&&ms_grain_set(g,0,1,12000));
    assert(ms_grain_set(g,0,2,15000)&&ms_grain_set(g,0,3,-500));
    assert(ms_grain_set(g,1,0,32768)&&ms_grain_set(g,1,1,12000));
    assert(ms_grain_set(g,1,2,18000)&&ms_grain_set(g,1,3,MS_GRAIN_SOFT));
    assert(ms_grain_get(g,0,3)==-500&&!ms_grain_set(g,0,0,13));
    r.routes=1; r.lfo[0]=(ms_lfo){1u<<25,MS_TRI}; r.route[0]=(ms_route){0,MS_MOD_SCAN,0,6000};
    ms_plan p; assert(ms_plan_compile(&p,&b,&r)&&p.grain_mask==1);
    int16_t out[4096]; ms_freeze_job job; ms_cache c;
    assert(ms_freeze_begin(&job,&p,out,4096,4096,0,0,0));
    int rc; do { rc=ms_freeze_step(&job,97); } while(!rc);
    assert(rc==1&&ms_freeze_finish(&job,&c));
    ms_voice v,w; ms_live l={32768,32768,32768,64};
    assert(ms_voice_start(&v,&p,65536,32768)&&ms_voice_start_frozen(&w,&p,&c,65536,32768));
    unsigned nz=0;
    for(unsigned i=0;i<4096;++i) {
        int32_t x=ms_voice_next(&v,&l);
        assert(x==ms_voice_next(&w,&l)); nz+=x!=0;
    }
    assert(nz>3000&&v.active);
    ms_pool pool; ms_pool_init(&pool,24,48); ms_pool_bank(&pool,&b);
    assert(ms_pool_patch(&pool,0,&r,0)&&ms_pool_patch(&pool,1,&r,&c));
    pool.part[0].live=pool.part[1].live=l;
    assert(ms_pool_note_on(&pool,0,60,127,65536)&&ms_pool_note_on(&pool,1,60,127,65536));
    int32_t x[128],y[128];
    for(unsigned j=0;j<32;++j) {
        ms_pool_render_track(&pool,0,x,128);ms_pool_render_track(&pool,1,y,128);
        assert(!memcmp(x,y,sizeof x));
    }
    g->reverse=32768;g->spread=0;g->pitch_jitter=0;g->density=0;g->scan=0;g->window=MS_GRAIN_TRI;
    assert(ms_plan_compile(&p,&b,&r)&&!ms_cache_matches(&c,&p));
    assert(ms_voice_start(&v,&p,UINT32_MAX,32768));
    unsigned changed=0;
    for(unsigned i=0;i<4096;++i) changed+=ms_voice_next(&v,&l)!=out[i];
    assert(changed>1000);
    /* One-frame source, arbitrary pitch and direction must stay in bounds. */
    b.slot[0]=(ms_pcm_sample){a,1,0,0}; ++b.generation;
    assert(ms_plan_compile(&p,&b,&r)&&ms_voice_start(&v,&p,UINT32_MAX,32768));
    for(unsigned i=0;i<1024;++i) ms_voice_next(&v,&l);
    g->log2_size=5;assert(!ms_plan_compile(&p,&b,&r));
    puts("Granular overlap, scan, jitter, reverse, page mapping, bounds and frozen/real-time equality passed");
    return 0;
}
