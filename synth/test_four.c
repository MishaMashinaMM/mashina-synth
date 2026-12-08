/* SPDX-License-Identifier: GPL-3.0-only */
#include "freeze_slots.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(void)
{
    _Static_assert(MS_TRACKS==4 && MS_NOTES==24 && MS_PCM_SLOTS==8,"performance architecture");
    static int16_t src[8][64], frozen[4][512];
    ms_bank b={0}; b.generation=1;
    for(unsigned i=0;i<8;++i) {
        for(unsigned j=0;j<64;++j) src[i][j]=(int16_t)((int)j*500-16000+(int)i*1000);
        b.slot[i]=(ms_pcm_sample){src[i],64,0,64};
    }
    ms_pool p; ms_slots slots;
    ms_pool_init(&p,MS_NOTES,MS_READERS); ms_pool_performance_limits(&p);
    ms_slots_init(&slots); ms_slots_bank(&slots,&p,&b);
    for(unsigned t=0;t<4;++t) {
        ms_recipe r={0};
        for(unsigned o=0;o<4;++o) r.osc[o]=(ms_osc_recipe){1,(uint8_t)((t*2+o)%8),8192,65536+o*16384};
        r.fold=(uint16_t)(t*4000);
        assert(ms_pool_patch(&p,t,&r,0));
        p.part[t].channel=1; p.part[t].live=(ms_live){32768,32768,32768,512};
        assert(ms_slots_begin(&slots,&p,t,frozen[t],512,512,1,128,16));
        assert(!ms_slots_step(&slots,&p,7));
        assert(!ms_slots_begin(&slots,&p,t,frozen[t],512,512,1,128,16));
        int rc; do {rc=ms_slots_step(&slots,&p,31);} while(!rc);
        assert(rc==1 && slots.cache[t].valid && p.part[t].cache==&slots.cache[t]);
    }
    assert(memcmp(frozen[0],frozen[1],sizeof frozen[0]));
    for(unsigned n=60;n<66;++n) assert(ms_pool_midi_on(&p,1,n,127)==4);
    assert(ms_pool_notes(&p)==24 && ms_pool_readers(&p)==24);
    for(unsigned t=0;t<4;++t) assert(ms_pool_track_notes(&p,t)==6);
    assert(!ms_pool_midi_on(&p,1,66,127));
    int32_t out[128];
    for(unsigned block=0;block<128;++block)
        for(unsigned t=0;t<4;++t) assert(ms_pool_render_track(&p,t,out,128)==6);
    assert(ms_pool_notes(&p)==24);
    ms_pool_note_off(&p,2,60);
    assert(ms_pool_note_on(&p,2,66,127,65536));
    assert(!ms_pool_note_on(&p,1,66,127,65536));
    assert(ms_pool_notes(&p)==24 && ms_pool_track_notes(&p,2)==6);
    assert(ms_slots_unfreeze(&slots,&p,3) && slots.cache[3].valid);
    assert(ms_pool_notes(&p)==18);
    for(unsigned n=60;n<66;++n) assert(ms_pool_note_on(&p,3,n,127,65536));
    assert(ms_pool_notes(&p)==24 && ms_pool_readers(&p)==42);
    assert(ms_slots_activate(&slots,&p,3));
    assert(ms_pool_notes(&p)==18);
    for(unsigned n=60;n<66;++n) assert(ms_pool_note_on(&p,3,n,127,65536));
    assert(ms_pool_readers(&p)==24);
    assert(!ms_slots_begin(&slots,&p,0,frozen[1],512,512,0,0,0));
    assert(!ms_slots_begin(&slots,&p,0,src[0],64,64,0,0,0));
    assert(ms_slots_begin(&slots,&p,0,frozen[0],512,512,1,128,16));
    assert(ms_pool_notes(&p)==18 && !slots.cache[0].valid);
    assert(!ms_slots_step(&slots,&p,17));
    ms_slots_cancel(&slots);
    assert(!ms_slots_activate(&slots,&p,0) && slots.cache[1].valid);
    assert(ms_slots_begin(&slots,&p,0,frozen[0],512,512,0,0,0));
    ms_slots_bank(&slots,&p,0); /* detach before source memory changes */
    ++b.generation; ms_slots_bank(&slots,&p,&b);
    assert(ms_slots_step(&slots,&p,1)==-1 && !ms_pool_notes(&p));
    for(unsigned t=0;t<4;++t) assert(!slots.cache[t].valid && p.part[t].configured && !p.part[t].cache);
    assert(ms_slots_begin(&slots,&p,0,frozen[0],512,512,0,0,0));
    ms_recipe changed=p.part[0].recipe; changed.fold=1;
    assert(ms_pool_patch(&p,0,&changed,0));
    assert(ms_slots_step(&slots,&p,512)==-1 && !slots.cache[0].valid);
    printf("Four tracks, four generated samples, 24 held frozen notes, 42-reader mixed mode, independent freeze and bank invalidation passed; pool %zu B, slot metadata/job %zu B\n",sizeof p,sizeof slots);
    return 0;
}
