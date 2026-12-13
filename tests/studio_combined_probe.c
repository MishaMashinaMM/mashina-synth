/* SPDX-License-Identifier: GPL-3.0-only */
#define main inherited_hostsim_main
#include "hostsim.c"
#undef main
#include <assert.h>
#include "../studio/output_rate.inc"
#if FS != 22050
#error STUDIO mixed probe requires 22 kHz
#endif

static const unsigned hits[8]={36,38,39,45,46,49,51,56};
static unsigned active_on(const track_t *t)
{
    unsigned n=0;
    for(unsigned i=0;i<NVOICE;++i)
        n+=t->v[i].active && t->v[i].stage!=4u;
    return n;
}

static void render(studio_output_state *state,int32_t *out,unsigned blocks)
{
    while(blocks--)studio_output_block(state,out);
}

int main(int argc,char **argv)
{
    assert(argc==2);
    unsigned total=(unsigned)atoi(argv[1]);
    assert(total==24 || total==32);
    unsigned drums=total==32?8:4;
    unsigned melodic=total-drums;
    studio_lean_enabled=1;
    studio_table_enabled=0;
    studio_filter_mode=1;
    host_tracks_init();
    mc_host=1;
    gov_cap=(uint8_t)total;
    assert(voice_cap()==32);
    for(unsigned t=0;t<5;++t){
        track_t *p=&trk[t];
        host_preset(p,0,0);
        p->p[P_VOICE]=V_POLY;
        p->p[P_AMODE]=p->p[P_MORPH]=p->p[P_FTYPE]=0;
        p->p[P_ATK]=p->p[P_DEC]=p->p[P_REL]=0;
        p->p[P_SUS]=127;
        p->p[P_E0]=t%5;
        p->p[P_E1]=8;
        p->p[P_E2]=(t==2 || t==4)?48:0;
        p->p[P_E3]=0;
        p->p[P_E4]=75+t*10;
        p->p[P_E5]=t==0?40:12;
        p->p[P_E6]=p->p[P_E7]=0;
        for(unsigned f=0;f<4;++f)p->p[P_DIST+f]=0;
        for(unsigned j=0;j<melodic/5+(t<melodic%5);++j)
            trk_note_on(p,36+t*5+j*3,90);
    }
    track_t *d=&trk[5];
    host_preset(d,STUDIO_DRUM_ID,0);
    for(unsigned f=0;f<4;++f)d->p[P_DIST+f]=0;
    assert(active_on(d)==0 && busy_now()==melodic);
    const unsigned kills=voice_kills;
    studio_output_state state={{0,0}};
    int32_t out[2*STUDIO_OUTPUT_FRAMES];
    uint64_t ns=0,energy=0,drum_energy=0;
    const unsigned blocks=FS/CTL;
    for(unsigned b=0;b<2*blocks;++b){
        /* Refresh before the shortest percussion tail can end. Repeated
         * hits exercise normal allocation without over-admitting slots. */
        if(!(b&3u)){
            for(unsigned j=0;j<drums;++j){
                trk_note_on(d,hits[j],105);
                trk_note_off(d,hits[j]);
            }
            assert(active_on(d)==drums && busy_now()==total);
            voice_work_t w=voice_work(0);
            assert(w.count==total && w.live==total*VOICE_REF_COST);
            assert(w.work<=voice_work_limit());
        }
        uint64_t start=now_ns();
        studio_output_block(&state,out);
        if(b>=blocks){
            ns+=now_ns()-start;
            for(unsigned j=0;j<2*STUDIO_OUTPUT_FRAMES;++j)
                energy+=(uint64_t)(out[j]<0?-(int64_t)out[j]:out[j]);
            drum_energy+=(unsigned)(d->peak<0?0:d->peak);
        }
        assert(busy_now()==total);
    }
    assert(energy>0 && drum_energy>0 && voice_kills==kills);
    printf("STUDIO mixed 22k: %u melodic + %u drums = %u, no steals, %.2f ns/output-frame, energy %llu\n",
           melodic,drums,total,(double)ns/(blocks*STUDIO_OUTPUT_FRAMES),(unsigned long long)energy);
    /* Reduce the common weighted allowance while all 32/24 sound. */
    gov_cap=(uint8_t)(total-4);
    voice_reduce_budget();
    assert(voice_work(0).live<=voice_work_limit());
    assert(voice_kills>kills);
    render(&state,out,8);
    assert(voice_work(0).work<=voice_work_limit());
    panic_all_req=1;
    render(&state,out,16);
    assert(busy_now()==0 && voice_work(0).work==0);
    /* Independent one-shot decay and hat choke in the common voice pool. */
    gov_cap=(uint8_t)total;
    trk_note_on(d,46,100);
    trk_note_off(d,46);
    render(&state,out,1);
    assert(active_on(d)==1);
    trk_note_on(d,42,100);
    render(&state,out,5);
    assert(active_on(d)==1);
    render(&state,out,2*blocks);
    assert(active_on(d)==0);
    puts("Shared governor reduction, panic, one-shot tails and hat choke passed");
    return 0;
}
