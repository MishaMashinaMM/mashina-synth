/* SPDX-License-Identifier: GPL-3.0-only */
#include "control_pages.h"
#include <assert.h>
#include <stdio.h>
int main(void)
{
    static int16_t wave[]={12000,12000,12000,12000};
    ms_bank b={0};b.generation=1;b.slot[3]=(ms_pcm_sample){wave,4,0,4};b.slot[63]=b.slot[3];
    ms_pool p;ms_pool_init(&p,24,48);ms_pool_bank(&p,&b);
    ms_adsr_default(&p.part[0].adsr);
    assert(ms_control_count(MS_UI_SEL)==2&&ms_control_count(MS_UI_ENV)==5&&ms_control_count(MS_UI_LFO)==3);
    assert(ms_control_turn(&p,0,MS_UI_SEL,0,0,0,1)&&p.part[0].recipe.osc[0].slot==3);
    assert(ms_control_turn(&p,0,MS_UI_SEL,0,0,0,1)&&p.part[0].recipe.osc[0].slot==63);
    assert(ms_control_turn(&p,0,MS_UI_SEL,0,0,0,-1)&&p.part[0].recipe.osc[0].slot==3);
    assert(ms_control_turn(&p,0,MS_UI_LFO,2,15,0,1)&&p.part[0].recipe.routes==16&&p.part[0].recipe.route[0].source==MS_ROUTE_OFF);
    assert(ms_control_turn(&p,0,MS_UI_LFO,2,15,3,20));
    assert(ms_control_turn(&p,0,MS_UI_SEL,0,0,0,-1)&&!p.part[0].recipe.osc[0].enabled);
    assert(!ms_pool_note_on(&p,0,60,127,65536));
    assert(ms_control_turn(&p,0,MS_UI_SEL,0,0,0,1));
    assert(ms_control_turn(&p,0,MS_UI_SEL,1,0,0,1)&&p.part[0].direct_slot==3);
    assert(ms_control_turn(&p,0,MS_UI_SEL,1,0,1,1)&&p.part[0].direct_slot==63);
    assert(ms_control_turn(&p,0,MS_UI_ENV,1,0,0,1)&&p.part[0].direct_slot==63&&p.part[0].recipe.env[0].attack==441);
    assert(ms_control_turn(&p,0,MS_UI_SEL,1,0,0,-1)&&p.part[0].direct_slot==MS_NONE&&p.part[0].direct_choice==63);
    assert(ms_control_turn(&p,0,MS_UI_SEL,1,0,0,1)&&p.part[0].direct_slot==63);
    p.part[0].adsr=(ms_adsr){1,1,16384,2,1};
    assert(ms_pool_note_on(&p,0,60,127,65536));
    int32_t out[128];ms_pool_render_track(&p,0,out,44);assert(out[43]==12000);
    ms_pool_render_track(&p,0,out,44);assert(out[43]==6000);
    ms_pool_render_track(&p,0,out,44);assert(out[43]==6000);
    ms_pool_note_off(&p,0,60);ms_pool_render_track(&p,0,out,88);assert(!ms_pool_notes(&p));
    assert(ms_control_rate_centi_hz(0)==1&&ms_control_rate_centi_hz(100)==5000);
    ms_pool q;ms_pool_init(&q,24,48);ms_pool_bank(&q,&b);
    assert(ms_control_ratio(&q,0,MS_UI_SEL,0,0,1)==0); /* OFF */
    assert(ms_control_turn(&q,0,MS_UI_SEL,0,0,1,1));
    assert(ms_control_ratio(&q,0,MS_UI_SEL,0,0,1)==500); /* S04 */
    assert(ms_control_turn(&q,0,MS_UI_SEL,0,0,1,1));
    assert(ms_control_ratio(&q,0,MS_UI_SEL,0,0,1)==1000); /* S64 */
    assert(ms_control_turn(&q,0,MS_UI_SEL,0,0,3,1));
    assert(ms_control_turn(&q,0,MS_UI_SEL,1,0,0,1));
    assert(ms_control_ratio(&q,0,MS_UI_SEL,1,0,1)==0); /* first populated */
    assert(ms_control_turn(&q,0,MS_UI_SEL,1,0,1,1));
    assert(ms_control_ratio(&q,0,MS_UI_SEL,1,0,1)==1000);
    assert(ms_control_turn(&q,0,MS_UI_SEL,1,0,0,-1));
    /* SOURCE order is OFF, four LFOs, four ENVs, OSC2, OSC4. */
    assert(ms_control_ratio(&q,0,MS_UI_LFO,2,0,0)==0);
    for(unsigned i=1;i<=10;++i) {
        assert(ms_control_turn(&q,0,MS_UI_LFO,2,0,0,1));
        assert(ms_control_ratio(&q,0,MS_UI_LFO,2,0,0)==(int32_t)i*100);
    }
    assert(q.part[0].recipe.route[0].source==7);
    assert(!ms_control_turn(&q,0,MS_UI_LFO,2,0,0,1));
    /* Only LEVEL, PITCH and FOLD are reachable in this PCM patch. */
    assert(q.part[0].recipe.route[0].target==MS_MOD_FOLD);
    assert(ms_control_ratio(&q,0,MS_UI_LFO,2,0,1)==1000);
    assert(ms_control_ratio(&q,0,MS_UI_LFO,2,0,2)==-1); /* PATCH fixed */
    assert(ms_control_turn(&q,0,MS_UI_LFO,2,0,1,-1));
    assert(ms_control_ratio(&q,0,MS_UI_LFO,2,0,1)==500);
    assert(ms_control_ratio(&q,0,MS_UI_LFO,2,0,2)==0); /* OSC2 */
    assert(ms_control_turn(&q,0,MS_UI_LFO,2,0,2,1));
    assert(ms_control_ratio(&q,0,MS_UI_LFO,2,0,2)==1000); /* OSC4 */
    assert(ms_control_turn(&q,0,MS_UI_LFO,2,0,1,-1));
    assert(ms_control_ratio(&q,0,MS_UI_LFO,2,0,1)==0);
    assert(ms_control_ratio(&q,0,MS_UI_LFO,2,0,3)==500);
    assert(ms_control_ratio(&q,0,MS_UI_LFO,0,0,0)==0);
    assert(ms_control_turn(&q,0,MS_UI_LFO,0,0,0,1));
    assert(ms_control_ratio(&q,0,MS_UI_LFO,0,0,0)==500);
    assert(ms_control_turn(&q,0,MS_UI_LFO,0,0,0,1));
    assert(ms_control_ratio(&q,0,MS_UI_LFO,0,0,0)==1000);
    puts("SEL sparse sources, retained DIRECT/PATCH, 16 route positions, ENV/LFO control model, live ADSR and full-span dynamic selector ranks passed");
    return 0;
}
