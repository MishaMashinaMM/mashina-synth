/* SPDX-License-Identifier: GPL-3.0-only */
#include "pool.h"
#include <assert.h>
#include <stdio.h>
int main(void)
{
    static int16_t wave[128];
    ms_bank b={0};b.generation=1;b.slot[0]=(ms_pcm_sample){wave,128,0,128};
    ms_recipe r={0};r.osc[0]=(ms_osc_recipe){1,0,32768,65536};
    ms_plan plan;assert(ms_plan_compile(&plan,&b,&r));
    unsigned pcm=ms_plan_cost(&plan);assert(pcm==4);
    ms_cache c;int16_t frozen[128];assert(ms_freeze_root(&c,&plan,frozen,128));
    ms_pool p;ms_pool_init(&p,24,48);ms_pool_performance_limits(&p);ms_pool_bank(&p,&b);
    for(unsigned t=0;t<4;++t) assert(ms_pool_patch(&p,t,&r,&c));
    for(unsigned t=0;t<4;++t)for(unsigned n=60;n<66;++n)assert(ms_pool_note_on(&p,t,n,127,65536));
    assert(ms_pool_notes(&p)==24&&ms_pool_cost(&p)==48);
    assert(!ms_pool_set_cost_budget(&p,32));
    ms_pool_panic(&p);
    r.wave[0].mode=MS_MODE_TABLE;r.wave[0].cycles=2;r.wave[0].log2_size=6;
    assert(ms_plan_compile(&plan,&b,&r)&&ms_plan_cost(&plan)>pcm);
    unsigned table=ms_plan_cost(&plan);
    r.wave[0].mode=MS_MODE_GRAIN;r.grain[0].log2_size=7;r.grain[0].density=32768;
    assert(ms_plan_compile(&plan,&b,&r)&&ms_plan_cost(&plan)>table);
    r.filter.mode=MS_FILTER_LP;r.filter.cutoff=10000;
    assert(ms_plan_compile(&plan,&b,&r));
    unsigned heavy=ms_plan_cost(&plan);assert(heavy==12);
    assert(ms_pool_patch(&p,0,&r,0)&&ms_pool_set_cost_budget(&p,heavy*2+2));
    assert(ms_pool_note_on(&p,0,60,127,65536)&&ms_pool_note_on(&p,0,61,127,65536));
    assert(ms_pool_note_on(&p,1,60,127,65536));
    assert(ms_pool_cost(&p)==26&&ms_pool_notes(&p)==3);
    assert(!ms_pool_note_on(&p,0,62,127,65536)&&ms_pool_cost(&p)==26);
    assert(ms_pool_note_on(&p,0,60,127,65536)&&ms_pool_cost(&p)==26);
    ms_pool_note_off(&p,0,61);
    assert(ms_pool_note_on(&p,0,62,127,65536)&&ms_pool_cost(&p)==26);
    ms_pool_stop_track(&p,0);assert(ms_pool_cost(&p)==2);
    ms_pool_panic(&p);assert(!ms_pool_cost(&p)&&ms_pool_set_cost_budget(&p,0));
    puts("Weighted admission: frozen capacity, PCM/table/grain/filter cost, atomic rejection, retrigger and release reclamation passed");
    return 0;
}
