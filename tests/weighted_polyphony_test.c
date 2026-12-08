/* SPDX-License-Identifier: GPL-3.0-only */
#define main hostsim_main
#include "hostsim.c"
#undef main
#include <assert.h>

static void reset_poly(uint32_t engine,int dual)
{
    memset(trk,0,sizeof trk);memset(&song,0,sizeof song);
    host_tracks_init();sys_load=LOAD_FULL;gov_lite=0;
    gov_cap=VOICE_BASELINE;load_tight=0;mc_off=0;mc_host_v12=dual;
    for(uint32_t i=0;i<NTRK;i++){
        host_preset(&trk[i],engine,0);
        trk[i].p[P_VOICE]=V_POLY;
        trk[i].p[P_MUTE]=0;trk[i].p[P_SUS]=127;
        trk[i].p[P_AMODE]=0;trk[i].p[P_HVEL]=0;
    }
}
static void populate(uint32_t n)
{
    for(uint32_t i=0;i<n;i++){
        trk_note_on(&trk[i%NTRK],48+i,100);
        voice_work_t w=voice_work(0);
        assert(w.count<=voice_cap());
        assert(w.live<=voice_work_limit());
        assert(w.work<=voice_work_limit()+VOICE_FADE_RESERVE);
    }
}
int main(void)
{
    reset_poly(ENGI_LOFI,1);
    populate(16);
    assert(voice_cap()==16 && voice_ref_cap()==12 && voices_busy()==16);
    printf("16 inexpensive LOFI voices at 12 reference units\n");
    reset_poly(ENGI_ANALOG,1);populate(12);
    assert(voices_busy()==12 && voice_work(0).live==48);
    gov_cap=16;populate(16);
    assert(voices_busy()==16);
    reset_poly(ENGI_FM6,1);populate(16);
    assert(voice_work(0).live<=48 && voices_busy()<=8);
    reset_poly(ENGI_ANALOG,0);populate(16);
    assert(voice_cap()==8 && voices_busy()<=8);
    reset_poly(ENGI_LOFI,1);sys_load=LOAD_ECO;populate(16);
    assert(voice_cap()==6 && voices_busy()<=6);
    reset_poly(ENGI_ANALOG,1);populate(12);
    voice_t *v=&trk[0].v[0];assert(v->active);
    voice_kill(v);
    voice_work_t w=voice_work(0);
    assert(w.work==48 && w.live==44);
    gov_cap=8;voice_reduce_budget();
    w=voice_work(0);assert(w.live<=32 && w.work==48);
    for(uint32_t i=1;i<NTRK;i++)
        assert(trk[i].v[0].active && trk[i].v[0].gate);
    for(uint32_t i=0;i<32;i++){
        int32_t out[2*CTL];mix_block(out,CTL);
    }
    assert(voice_work(0).work<=32);
    puts("PASS: weighted limits, one core/ECO ceilings, accounted fades, protected notes");
    return 0;
}
