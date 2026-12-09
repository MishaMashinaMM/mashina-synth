/* SPDX-License-Identifier: GPL-3.0-only */
#include "engine.h"
#include <assert.h>
#include <stdio.h>
int main(void)
{
    static const int16_t a[]={-32768,1000,2000,32767};
    static const int16_t b[]={-32768,-1000,4000,32767};
    static const int16_t d[]={5000,-4000,3000,-2000};
    ms_bank bank={0};
    bank.generation=1;
    bank.slot[0]=(ms_pcm_sample){a,4,1,4};
    bank.slot[1]=(ms_pcm_sample){b,4,1,4};
    bank.slot[7]=(ms_pcm_sample){d,4,1,4};
    ms_recipe r={0};
    r.osc[0]=(ms_osc_recipe){1,0,8192,65536};
    r.osc[2]=(ms_osc_recipe){1,7,8192,65536};
    r.osc[3]=(ms_osc_recipe){1,1,16384,65536};
    ms_plan p;
    assert(ms_plan_compile(&p,&bank,&r) && p.count==3);
    ms_cache c;
    int16_t dst[4];
    assert(!ms_freeze_root(&c,&p,dst,3));
    assert(ms_freeze_root(&c,&p,dst,4));
    ms_voice v,w;
    ms_live live={32768,32768,32768,4096};
    assert(ms_voice_start(&v,&p,65536,32768));
    assert(ms_voice_start_frozen(&w,&p,&c,65536,32768));
    assert(v.count==3 && w.count==1);
    for (unsigned i=0;i<25;++i) {
        if (i==7) { live.cutoff=8192; live.level=16384; }
        if (i==14) { ms_voice_release(&v); ms_voice_release(&w); }
        assert(ms_voice_next(&v,&live)==ms_voice_next(&w,&live));
    }
    assert(!v.active && !w.active);
    ms_recipe ring={0};
    ring.interaction=MS_RING;
    ring.osc[0]=(ms_osc_recipe){1,0,32768,65536};
    ring.osc[1]=(ms_osc_recipe){1,1,32768,65536};
    assert(ms_plan_compile(&p,&bank,&ring));
    assert(!ms_cache_matches(&c,&p));
    assert(ms_freeze_root(&c,&p,dst,4) && dst[0]==32767);
    assert(ms_voice_start(&v,&p,65536,32768));
    assert(ms_voice_start_frozen(&w,&p,&c,65536,32768));
    live=(ms_live){32768,32768,32768,32768};
    for (unsigned i=0;i<20;++i)
        assert(ms_voice_next(&v,&live)==ms_voice_next(&w,&live));
    ++bank.generation;
    assert(!ms_plan_current(&p) && !ms_cache_matches(&c,&p));
    assert(!ms_voice_start_frozen(&w,&p,&c,65536,32768));
    assert(ms_plan_compile(&p,&bank,&ring));
    assert(!ms_cache_matches(&c,&p));
    ring.osc[1].rate_q16=32768;
    assert(ms_plan_compile(&p,&bank,&ring));
    assert(!ms_freeze_root(&c,&p,dst,4));
    assert(ms_voice_start(&v,&p,65536,32768));
    ring.osc[1].slot=MS_SAMPLE_SLOTS;
    assert(!ms_plan_compile(&p,&bank,&ring));
    puts("Unified engine: layering, ring, specialization, root freeze, live controls and invalidation passed");
    return 0;
}
