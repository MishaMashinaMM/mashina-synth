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
    /* Exercise every edit mode on a fresh, valid source with 8 cycles. */
    static int16_t table[1024];for(unsigned i=0;i<1024;++i)table[i]=(i&64)?12000:-12000;
    ms_bank eb={0};eb.generation=1;eb.slot[0]=(ms_pcm_sample){table,1024,0,1024};eb.slot[1]=(ms_pcm_sample){wave,4,0,4};
    ms_pool e;ms_pool_init(&e,24,48);ms_pool_bank(&e,&eb);
    assert(ms_control_turn(&e,0,MS_UI_SEL,0,0,0,1));
    assert(ms_edit_count(&e,0,0)==2&&ms_edit_count(&e,0,1)==1&&ms_edit_count(&e,0,MS_EDIT_PATCH)==3);
    assert(ms_control_turn(&e,0,MS_UI_EDIT,0,0,2,12)&&e.part[0].recipe.osc[0].rate_q16==131072);
    assert(ms_control_turn(&e,0,MS_UI_EDIT,0,0,3,10));
    ms_control_cell cell;assert(ms_control_get(&e,0,MS_UI_EDIT,0,0,3,&cell)&&cell.value==10);
    assert(ms_control_turn(&e,0,MS_UI_EDIT,1,0,2,2)&&e.part[0].recipe.pcm[0].loop==MS_PCM_REGION_LOOP);
    assert(ms_control_turn(&e,0,MS_UI_EDIT,1,0,3,1)&&e.part[0].recipe.pcm[0].reverse);
    assert(ms_control_turn(&e,0,MS_UI_EDIT,0,0,0,1)&&e.part[0].plan.wave_mask==1);
    assert(e.part[0].recipe.wave[0].log2_size==7&&e.part[0].recipe.wave[0].cycles==8);
    assert(ms_control_turn(&e,0,MS_UI_EDIT,1,0,1,1)&&e.part[0].recipe.wave[0].cycles==4);
    assert(ms_control_turn(&e,0,MS_UI_EDIT,1,0,3,32)&&e.part[0].recipe.wave[0].scan>0);
    assert(ms_control_turn(&e,0,MS_UI_EDIT,0,0,0,1)&&e.part[0].plan.grain_mask==1&&ms_edit_count(&e,0,0)==3);
    assert(ms_control_turn(&e,0,MS_UI_EDIT,1,0,0,-1)&&e.part[0].recipe.grain[0].log2_size==9);
    assert(ms_control_turn(&e,0,MS_UI_EDIT,2,0,3,1)&&e.part[0].recipe.grain[0].window==MS_GRAIN_SOFT);
    assert(ms_control_turn(&e,0,MS_UI_EDIT,0,MS_EDIT_PATCH,0,1)&&e.part[0].recipe.filter.mode==MS_FILTER_LP);
    assert(ms_control_turn(&e,0,MS_UI_EDIT,1,MS_EDIT_PATCH,0,1)&&e.part[0].recipe.interaction==MS_PAIRS&&e.part[0].recipe.pair[0].mode==MS_PAIR_RING);
    assert(ms_control_turn(&e,0,MS_UI_EDIT,2,MS_EDIT_PATCH,2,20)&&e.part[0].recipe.fold>0);
    /* Incompatible source preserves original geometry. */
    assert(ms_control_turn(&e,0,MS_UI_EDIT,0,0,0,-1));
    ms_wave old=e.part[0].recipe.wave[0];
    assert(ms_control_turn(&e,0,MS_UI_SEL,0,0,0,1)&&e.part[0].recipe.wave[0].mode==MS_MODE_TABLE);
    assert(e.part[0].plan.mismatch_mask==1&&!e.part[0].plan.count);
    assert(e.part[0].recipe.wave[0].cycles==old.cycles&&e.part[0].recipe.wave[0].log2_size==old.log2_size);
    assert(ms_control_turn(&e,0,MS_UI_SEL,0,0,0,-1)&&e.part[0].plan.wave_mask==1&&!e.part[0].plan.mismatch_mask);
    assert(ms_control_turn(&e,0,MS_UI_SEL,1,0,0,1));
    assert(ms_control_turn(&e,0,MS_UI_EDIT,0,0,1,1)&&e.part[0].direct_slot==0);
    /* Macro changes use stable addresses and preserve existing notes. */
    assert(ms_pool_select_synth(&e,0));assert(ms_pool_note_on(&e,0,60,127,65536));
    unsigned notes=ms_pool_track_notes(&e,0);
    assert(ms_macro_control_set(&e,0,MS_MC_OSC,1,64));
    assert(e.part[0].recipe.osc[0].gain==16513&&ms_pool_track_notes(&e,0)==notes);
    assert(ms_control_count(MS_UI_HOME)==2);
    assert(ms_control_turn(&e,0,MS_UI_HOME,1,0,0,1));
    assert(e.part[0].recipe.osc[0].gain==16513+328&&ms_pool_track_notes(&e,0)==notes);
    assert(!ms_control_turn(&e,0,MS_UI_HOME,1,0,1,1));
    assert(ms_macro_control_set(&e,0,MS_MC_TABLE,67,127));
    assert(e.part[0].recipe.wave[0].scan==32768&&ms_pool_track_notes(&e,0)==notes);
    assert(!ms_macro_control_set(&e,0,MS_MC_GRAIN,65,127));
    assert(ms_macro_control_set(&e,0,MS_MC_HOME,1,0)&&e.part[0].live.cutoff==0);
    assert(ms_pool_select_direct(&e,0,0));assert(!ms_macro_control_set(&e,0,MS_MC_TABLE,67,0));
    assert(ms_macro_control_set(&e,0,MS_MC_HOME,1,127));
    const uint8_t m[]={24,0,MS_MC_HOME,1,MS_MC_ON,16,112};
    assert(ms_macro_row_valid(m)&&ms_macro_value(m,0)==16&&ms_macro_value(m,127)==112&&ms_macro_value(m,64)==64);
    uint8_t reverse[7]={24,0,MS_MC_HOME,1,MS_MC_ON|MS_MC_REV|MS_MC_TGL,16,112};
    assert(ms_macro_value(reverse,63)==112&&ms_macro_value(reverse,64)==16);
    puts("REC macro absolute targets, live reader preservation, mode suspension passed");
    puts("SEL/ENV/LFO and EDIT: PCM, TABLE, GRAIN, pitch, filter, pairs, fold, source bounds and DIRECT preservation passed");
    return 0;
}
