/* SPDX-License-Identifier: GPL-3.0-only */
/* Included after the inherited vertical bar renderer, before ui_draw_body. */
/* Common footer; cached separately from parameter regions. */
static uint32_t ms_footer_sig=UINT32_MAX;
static void ms_footer(const char *family,const char *title,const char *extra,unsigned badge,unsigned page,unsigned count)
{
    uint32_t sig=str_hash(str_hash(str_hash(2166136261u,family),title),extra);
    sig=(sig^page^(count<<8)^(badge<<16))*16777619u;
    if(sig==ms_footer_sig&&!ui.force)return;
    ms_footer_sig=sig;
    char pos[8];fmt_int(pos,page+1);unsigned n=str_len(pos);pos[n++]='/';fmt_int(pos+n,count);
    cv_begin(240,18,T_BG);
    cv_rect(3,1,43,16,T_VALUE);cv_text_in(5,1,39,&AF_S,family,T_INK,T_VALUE);
    cv_rect(48,1,92,16,RGB(58,58,58));cv_text_in(54,1,80,&AF_S,title,T_TEXT,RGB(58,58,58));
    if(extra[0]){if(badge){cv_rect(144,1,67,16,T_VALUE);cv_text_in(148,1,59,&AF_S,extra,T_INK,T_VALUE);}
        else cv_text_in(143,1,69,&AF_X,extra,T_VALUE,T_BG);}
    cv_text_r(237,1,&AF_S,pos,T_VALUE,T_BG);cv_blit(0,222);
}
#include "../../synth/fm1_glo.c"
#include "../../synth/fm1_save.c"
static void ms_ui_return_redraw(void);
#include "../../synth/fm1_render.c"
#include "../../synth/fm1_arp.c"
#include "../../synth/fm1_samples.c"
static unsigned ms_ui_section(void)
{
    if(!ms_fm1_ready||ui.menu||ui.layer||name_on()||dlg_on()||gen_on()||mac_latch||cm_ui_open||ui.drum_map_open||ui.drum_perf_open)return MS_UI_NONE;
    if(ui.home)return MS_UI_HOME;
    unsigned fam=PAGES[ui.page].fam;
    if(fam==FAM_SAVE)return MS_UI_SAVE;
    if(fam==FAM_ARP)return MS_UI_ARP;
    if((fam==FAM_TRK||fam==FAM_GLO)&&!str_eq(PAGES[ui.page].title,"BLUETOOTH"))return MS_UI_GLO;
    return fam==FAM_SCL?MS_UI_SEL:fam==FAM_ENV?MS_UI_ENV:fam==FAM_LFO?MS_UI_LFO:fam==FAM_EDIT?MS_UI_EDIT:MS_UI_NONE;
}
static unsigned ms_ui_target(unsigned section,unsigned t)
{return section==MS_UI_EDIT?ms_pages.edit_target[t]:ms_pages.route[t];}
static unsigned ms_ui_page(unsigned section,unsigned t)
{
    if(section==MS_UI_HOME)return home_set();
    if(section==MS_UI_ARP)return ms_arp_page;
    if(section!=MS_UI_EDIT)return ms_pages.page[section];
    unsigned target=ms_pages.edit_target[t],count=ms_edit_count(&ms_fm1_pool,t,target);
    uint8_t *v=&ms_pages.edit_page[t][target];
    if(*v>=count)*v=(uint8_t)(count-1);
    return *v;
}
static void ms_ui_select(unsigned section,unsigned t,int32_t delta)
{
    if(section==MS_UI_ARP){ms_arp_page=(uint8_t)clamp((int32_t)ms_arp_page+delta,0,1);return;}
    if(section==MS_UI_EDIT) {
        unsigned target=ms_pages.edit_target[t],count=ms_edit_count(&ms_fm1_pool,t,target);
        ms_pages.edit_page[t][target]=(uint8_t)clamp((int32_t)ms_ui_page(section,t)+delta,0,(int32_t)count-1);
    } else ms_pages.page[section]=(uint8_t)clamp((int32_t)ms_pages.page[section]+delta,0,(int32_t)ms_control_count(section)-1);
}
static uint32_t ms_ui_draw_signature=UINT32_MAX,ms_fx_view=UINT32_MAX;
static unsigned ms_ui_owner=UINT32_MAX;
static uint8_t ms_ble_view,ms_menu_view=255;
static void ms_ui_return_redraw(void){ms_ui_draw_signature=UINT32_MAX;ms_arp_sig=UINT32_MAX;ms_save_view=255;ms_glo_invalidate();ms_save_invalidate();ms_footer_sig=UINT32_MAX;ms_fx_view=UINT32_MAX;ms_ble_view=0;ms_menu_view=255;ui.force=1;}
/* Entry/exit invalidates the screen caches once, including when a modal
 * overlays a remembered page. Parameter edits do not change the owner. */
static void ms_ui_foreground_tick(void)
{
    unsigned sec=ms_ui_section(),owner=ms_render_open?1:ms_samples_open?2:
        ui.menu?3:cm_ui_open?4:ui.layer||mac_latch?5:dlg_on()||name_on()?6:
        ui.uboot?7:sec?0x100u+sec:0x200u+ui.page;
    if(owner!=ms_ui_owner){ms_ui_owner=owner;ms_ui_return_redraw();}
}
static void ms_ui_draw_pages(unsigned section)
{
    if(section==MS_UI_ARP){ms_arp_draw();ms_glo_invalidate();ms_save_invalidate();ms_save_view=255;ms_ui_draw_signature=UINT32_MAX;return;}
    ms_arp_sig=UINT32_MAX;
    if(section==MS_UI_GLO){ms_glo_draw();ms_save_invalidate();ms_save_view=255;ms_ui_draw_signature=UINT32_MAX;return;}
    if(section==MS_UI_SAVE){ms_save_draw();ms_glo_invalidate();ms_ui_draw_signature=UINT32_MAX;return;}
    ms_save_invalidate();ms_save_view=255;ms_glo_invalidate();
    unsigned t=song.sel<MS_TRACKS?song.sel:0,page=ms_ui_page(section,t),route=ms_ui_target(section,t);
    ms_part *p=&ms_fm1_pool.part[t];
    uint32_t sig=section|(page<<4)|(t<<8)|((uint32_t)ms_active_project<<12)|((uint32_t)(p->direct_slot<64)<<20)|(route<<21);
    if(section==MS_UI_EDIT) {
        unsigned mode=route<MS_EDIT_PATCH?p->recipe.wave[route].mode:0;
        unsigned count=ms_edit_count(&ms_fm1_pool,t,route);
        sig|=(mode<<25)|(count<<27);
    }
    if(p->plan.missing_mask||p->plan.mismatch_mask||(p->direct_slot<64&&!ms_pcm_valid(&ms_demo_catalog.bank.slot[p->direct_slot])))sig^=0x80000000u;
    unsigned full=ms_ui_draw_signature==UINT32_MAX||((sig^ms_ui_draw_signature)&15u)!=0;
    if(full)lcd_fill(0,0,240,240,T_BG);
    ui.force=(uint8_t)full;
    {
    char top[32]="T1  SYNTH",right[20]="PROJECT -";
    top[1]=(char)('1'+t);
    if(p->direct_slot<64)str_cpy(top+4,"DIRECT",sizeof top-4);
    if(section==MS_UI_EDIT&&route<MS_EDIT_PATCH) {
        const ms_osc_recipe *o=&p->recipe.osc[route];
        if(o->enabled) {
            unsigned n=o->slot+1;right[0]='S';right[1]=(char)('0'+n/10);right[2]=(char)('0'+n%10);right[3]=0;
        } else str_cpy(right,"OFF",sizeof right);
    }
    if(ms_active_project<4&&(section!=MS_UI_EDIT||route==MS_EDIT_PATCH))right[8]=(char)('A'+ms_active_project);
    if(p->plan.mismatch_mask)str_cpy(right,"SAMPLE MISMATCH",sizeof right);
    else if(p->plan.missing_mask||(p->direct_slot<64&&!ms_pcm_valid(&ms_demo_catalog.bank.slot[p->direct_slot])))str_cpy(right,"SAMPLE MISSING",sizeof right);
    static uint32_t header=UINT32_MAX;
    uint32_t hs=str_hash(str_hash(2166136261u,top),right)^((uint32_t)!!trk[t].p[P_MUTE]*0x9e3779b9u);
    if(full||hs!=header){header=hs;
    cv_begin(240,24,T_BG);
    cv_text(4,4,&AF_M,top,trk[t].p[P_MUTE]?T_DIM:T_VALUE);
    cv_text_r(196,4,&AF_S,right,T_VALUE,T_BG);
    cv_blit(0,0);}
    }
    for(unsigned k=0;k<4;++k) {
        ms_control_cell c;char val[16];const char *v;
        if(!ms_control_get(&ms_fm1_pool,t,section,page,route,k,&c))continue;
        v=c.named;
        if(!v) {
            if(!c.label[0])val[0]=0;
            else if(section==MS_UI_SEL){val[0]='S';val[1]=(char)('0'+c.value/10);val[2]=(char)('0'+c.value%10);val[3]=0;}
            else if(section==MS_UI_LFO&&page<2&&(k&1)) {
                unsigned hz=ms_control_rate_centi_hz((unsigned)c.value);fmt_int(val,hz/100);
                unsigned n=str_len(val);val[n]='.';val[n+1]=(char)('0'+(hz/10)%10);val[n+2]=(char)('0'+hz%10);val[n+3]=0;
            } else if(c.unit[0]=='%')fmt_int(val,(c.value*100+(c.value>=0?16384:-16384))/32768);
            else if(section==MS_UI_EDIT&&str_eq(c.unit,"pow2"))fmt_int(val,1u<<c.value);
            else fmt_int(val,c.value);
            v=val;
        }
        int32_t ratio=ms_control_ratio(&ms_fm1_pool,t,section,page,route,k);
        card_bip=c.kind==MS_BAR_BIPOLAR;
        draw_engine_grid_cell(k,c.label,v,str_eq(c.unit,"pow2")?"frm":c.unit,c.active?T_VALUE:T_DIM,ratio,k==ui.hot_col&&ui.hot_t,c.kind==MS_BAR_SELECTOR,c.kind==MS_BAR_SELECTOR);
    }
    const char *family=section==MS_UI_SEL?"SEL":section==MS_UI_ENV?"ENV":section==MS_UI_LFO?"LFO":section==MS_UI_EDIT?"EDIT":"HOME";
    unsigned count=section==MS_UI_EDIT?ms_edit_count(&ms_fm1_pool,t,route):section==MS_UI_HOME?2:ms_control_count(section);
    char extra[12]="";unsigned badge=0;
    if(section==MS_UI_LFO&&page==2){str_cpy(extra,"MOD: ",sizeof extra);fmt_int(extra+5,route+1);badge=1;}
    if(section==MS_UI_EDIT){str_cpy(extra,route==MS_EDIT_PATCH?"PATCH":"OSC: 1",sizeof extra);if(route<MS_EDIT_PATCH)extra[5]=(char)('1'+route);badge=1;}
    ms_footer(family,section==MS_UI_EDIT?ms_edit_title(&ms_fm1_pool,t,route,page):ms_control_title(section,page),extra,badge,page,count);
    ms_ui_draw_signature=sig;
    if(ui.hot_t)--ui.hot_t;
    ui.force=0;
}
