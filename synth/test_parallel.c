/* SPDX-License-Identifier: GPL-3.0-only */
#include "pool.h"
#include <assert.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>
enum { FRAMES=32 };
typedef struct {
    ms_pool *pool;
    uint32_t mask;
    int32_t out[MS_TRACKS*FRAMES];
    unsigned count[MS_TRACKS];
} worker;
static void *render(void *arg)
{
    worker *w=arg;
    ms_pool_render_mask(w->pool,w->mask,w->out,FRAMES,FRAMES,w->count);
    return 0;
}
static void setup(ms_pool *p,const ms_bank *b)
{
    ms_pool_init(p,MS_NOTES,MS_READERS);ms_pool_performance_limits(p);ms_pool_bank(p,b);
    ms_recipe r={0};
    r.osc[0]=(ms_osc_recipe){1,0,16384,65536};
    r.osc[1]=(ms_osc_recipe){1,1,16384,32768};
    assert(ms_pool_patch(p,0,&r,0));
    r.routes=2;r.lfo[0]=(ms_lfo){UINT32_C(0x01000000),MS_TRI};
    r.route[0]=(ms_route){0,MS_MOD_GAIN,0,4096};
    r.env[0]=(ms_mod_env){8,40,60,16384};
    r.route[1]=(ms_route){MS_SOURCE_ENV,MS_MOD_RATE,1,4096};
    assert(ms_pool_patch(p,1,&r,0));
    assert(p->part[1].plan.route_count==2);
    for(unsigned t=0;t<2;++t){
        p->part[t].live=(ms_live){32768,32768,32768,8192};
        ms_adsr_default(&p->part[t].adsr);
        for(unsigned k=60;k<64;++k)assert(ms_pool_note_on(p,t,k,110,ms_midi_pitch(k)));
    }
}
int main(void)
{
    static int16_t wave[128];static int8_t wave8[128];
    for(unsigned i=0;i<128;++i){wave[i]=(int16_t)((int)i*400-25000);wave8[i]=(int8_t)((int)i-64);}
    ms_bank bank={0};bank.generation=1;
    bank.slot[0]=(ms_pcm_sample){wave,128,0,128,0};
    bank.slot[1]=(ms_pcm_sample){wave8,128,0,128,1};
    bank.sample_rate[0]=44100;bank.sample_rate[1]=11025;
    static ms_pool serial,parallel;
    setup(&serial,&bank);setup(&parallel,&bank);
    for(unsigned block=0;block<48;++block){
        if(block==12){ms_pool_note_off(&serial,0,60);ms_pool_note_off(&parallel,0,60);}
        if(block==20){ms_pool_note_off(&serial,1,62);ms_pool_note_off(&parallel,1,62);}
        uint32_t all=ms_pool_active_mask(&parallel),split=ms_pool_split_mask(&parallel,all,4);
        assert(!(split&~all)&&split&&split!=all);
        worker a={.pool=&parallel,.mask=all&~split},b={.pool=&parallel,.mask=split};
        pthread_t thread;assert(!pthread_create(&thread,0,render,&b));
        render(&a);assert(!pthread_join(thread,0));
        for(unsigned t=0;t<MS_TRACKS;++t){
            int32_t ref[FRAMES];unsigned count=ms_pool_render_track(&serial,t,ref,FRAMES);
            assert(count==a.count[t]+b.count[t]);
            for(unsigned f=0;f<FRAMES;++f)assert(ref[f]==a.out[t*FRAMES+f]+b.out[t*FRAMES+f]);
        }
        assert(ms_pool_notes(&serial)==ms_pool_notes(&parallel));
        assert(ms_pool_readers(&serial)==ms_pool_readers(&parallel));
    }
    ms_governor g={0};
    ms_pool_govern(&parallel,&g,1,1,0,1,2);
    assert(ms_pool_cost(&parallel)<=parallel.cost_budget);
    assert(ms_pool_notes(&parallel)<8);
    assert(ms_pool_has_tail(&parallel));
    int32_t fade[32]={0};
    for(unsigned t=0;t<MS_TRACKS;++t)ms_pool_render_tail(&parallel,t,fade,32);
    assert(!ms_pool_has_tail(&parallel));
    ms_pool_panic(&parallel);
    for(unsigned i=0;i<500;++i)ms_pool_govern(&parallel,&g,0,0,1,0,2);
    assert(g.cap>=32&&g.cap<=33);
    puts("Parallel PCM8/PCM16, LFO/ENV, envelopes, release, exact per-track sums and overload governor passed");
    return 0;
}
