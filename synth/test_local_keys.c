/* SPDX-License-Identifier: GPL-3.0-only */
#include "local_keys.h"
#include <assert.h>
#include <stdio.h>
int main(void)
{
    ms_local_keys s={0};
    for(unsigned m=0;m<16;++m) {
        assert(ms_local_targets(MS_LOCAL_ALL,0,m)==m);
        for(unsigned t=0;t<4;++t) assert(ms_local_targets(MS_LOCAL_SELECTED,t,m)==(m&(1u<<t)));
    }
    for(unsigned t=0;t<4;++t) assert(ms_local_press(&s,0,t,60+t*12));
    assert(!ms_local_press(&s,1,0,60)); /* shared pitch */
    assert(ms_local_release(&s,0,0)==-1&&ms_local_held(&s,0,60));
    assert(ms_local_release(&s,1,0)==60&&!ms_local_held(&s,0,60));
    ms_local_clear_track(&s,1); /* mute while held */
    assert(ms_local_release(&s,0,1)==-1&&!ms_local_track_held(&s,1));
    assert(ms_local_release(&s,0,2)==84&&ms_local_release(&s,0,3)==96);
    assert(ms_local_press(&s,26,3,127)&&ms_local_release(&s,26,3)==127);
    assert(ms_local_press(&s,0,0,0)&&ms_local_release(&s,0,0)==0);
    /* Six physical key presses, four independently routed frozen tracks. */
    static int16_t src[16],dst[16];ms_bank bank={0};bank.generation=1;
    bank.slot[0]=(ms_pcm_sample){src,16,0,16};
    ms_recipe r={0};r.osc[0]=(ms_osc_recipe){1,0,32768,65536};
    ms_plan p;ms_cache c;assert(ms_plan_compile(&p,&bank,&r)&&ms_freeze_root(&c,&p,dst,16));
    ms_pool pool;ms_pool_init(&pool,24,48);ms_pool_performance_limits(&pool);ms_pool_bank(&pool,&bank);
    for(unsigned t=0;t<4;++t) assert(ms_pool_patch(&pool,t,&r,&c));
    for(unsigned k=0;k<6;++k) for(unsigned t=0;t<4;++t) {
        unsigned pitch=60+k+t;
        assert(ms_local_press(&s,k,t,pitch)&&ms_pool_note_on(&pool,t,pitch,100,ms_midi_pitch(pitch)));
    }
    assert(ms_pool_notes(&pool)==24);
    ms_pool_stop_track(&pool,2);ms_local_clear_track(&s,2);
    assert(ms_pool_notes(&pool)==18);
    for(unsigned k=0;k<6;++k) for(unsigned t=0;t<4;++t) {
        int pitch=ms_local_release(&s,k,t);
        if(pitch>=0) ms_pool_note_off(&pool,t,(unsigned)pitch);
    }
    int32_t out[128];for(unsigned t=0;t<4;++t) ms_pool_render_track(&pool,t,out,128);
    assert(!ms_pool_notes(&pool));
    printf("All 16 local mute combinations, selected mode, key ownership, 24 frozen notes and mute isolation passed; snapshots %zu B\n",sizeof s);
    return 0;
}
