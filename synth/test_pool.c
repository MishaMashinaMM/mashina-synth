/* SPDX-License-Identifier: GPL-3.0-only */
#include "pool.h"
#include <assert.h>
#include <stdio.h>
int main(void)
{
    static const int16_t a[]={10000,-10000,20000,-20000};
    static const int16_t b[]={-4000,4000,-8000,8000};
    ms_bank bank={0};
    bank.generation=1;
    bank.slot[0]=(ms_pcm_sample){a,4,0,4};
    bank.slot[1]=(ms_pcm_sample){b,4,0,4};
    ms_recipe recipe={0};
    for (unsigned i=0;i<4;++i) recipe.osc[i]=(ms_osc_recipe){1,(uint8_t)(i%2),8192,65536};
    ms_plan plan; ms_cache cache; int16_t frozen[4];
    assert(ms_plan_compile(&plan,&bank,&recipe));
    assert(ms_freeze_root(&cache,&plan,frozen,4));
    ms_pool p;
    ms_pool_init(&p,32,16); ms_pool_bank(&p,&bank);
    assert(ms_pool_patch(&p,0,&recipe,0));
    for (unsigned i=60;i<64;++i) assert(ms_pool_midi_on(&p,1,i,127)==1);
    assert(ms_pool_notes(&p)==4 && ms_pool_readers(&p)==16);
    assert(!ms_pool_midi_on(&p,1,64,127));
    assert(ms_pool_notes(&p)==4 && ms_pool_readers(&p)==16);
    ms_pool_midi_off(&p,1,60);
    assert(ms_pool_midi_on(&p,1,64,127)==1);
    assert(ms_pool_notes(&p)==4 && ms_pool_readers(&p)==16);
    ms_pool_panic(&p);
    assert(ms_pool_patch(&p,0,&recipe,&cache));
    for (unsigned i=60;i<76;++i) assert(ms_pool_midi_on(&p,1,i,127)==1);
    assert(ms_pool_notes(&p)==16 && ms_pool_readers(&p)==16);
    assert(!ms_pool_midi_on(&p,1,76,127));
    ms_pool_panic(&p);
    assert(ms_pool_patch(&p,1,&recipe,0));
    p.part[0].channel=p.part[1].channel=1;
    p.part[1].low=61;
    p.part[0].live=p.part[1].live=(ms_live){32768,32768,32768,8192};
    assert(ms_pool_midi_on(&p,1,60,127)==1);
    assert(ms_pool_midi_on(&p,1,61,127)==2);
    assert(ms_pool_notes(&p)==3 && ms_pool_readers(&p)==6);
    int16_t stereo[64];
    ms_pool_render(&p,stereo,32);
    ms_pool_midi_off(&p,1,60); ms_pool_midi_off(&p,1,61);
    ms_pool_render(&p,stereo,32);
    assert(!ms_pool_notes(&p) && !ms_pool_readers(&p));
    ms_pool_panic(&p);
    assert(ms_pool_patch(&p,1,&recipe,0));
    p.part[1].low=0;
    assert(ms_pool_note_on(&p,0,60,127,65536));
    assert(ms_pool_note_on(&p,1,60,127,65536));
    int32_t x[32],y[32];
    assert(ms_pool_render_track(&p,0,x,32)==1);
    assert(ms_pool_render_track(&p,1,y,32)==1);
    for(unsigned i=0;i<32;++i) assert(x[i]==y[i]);
    ms_pool_bank(&p,0);
    assert(!ms_pool_notes(&p) && !ms_pool_readers(&p) && p.part[0].configured);
    ++bank.generation; ms_pool_bank(&p,&bank);
    assert(!p.part[0].cache && ms_plan_current(&p.part[0].plan));
    assert(!ms_pool_patch(&p,0,&recipe,&cache));
    assert(ms_pool_note_on(&p,0,60,127,65536));
    assert(ms_pool_readers(&p)==4);
    ++bank.generation; ms_pool_render(&p,stereo,32);
    assert(!ms_pool_notes(&p) && !ms_pool_readers(&p));
    assert(ms_midi_pitch(48)==32768 && ms_midi_pitch(60)==65536 && ms_midi_pitch(72)==131072);
    printf("Pool tests passed; host pool %zu B; note %zu B; reader %zu B\n",sizeof p,sizeof(ms_note),sizeof(ms_reader));
    return 0;
}
