/* SPDX-License-Identifier: GPL-3.0-only */
/* Included after the inherited vertical bar renderer, before ui_draw_body. */
static unsigned ms_ui_section(void)
{
    if(!ms_fm1_ready||ui.menu||ui.layer||name_on()||dlg_on()||gen_on()||mac_latch||cm_ui_open||ui.drum_map_open||ui.drum_perf_open)return MS_UI_NONE;
    if(ui.home)return home_macros()?MS_UI_NONE:MS_UI_HOME;
    unsigned fam=PAGES[ui.page].fam;
    return fam==FAM_SCL?MS_UI_SEL:fam==FAM_ENV?MS_UI_ENV:fam==FAM_LFO?MS_UI_LFO:MS_UI_NONE;
}
static uint32_t ms_ui_draw_signature=UINT32_MAX;
static void ms_ui_draw_pages(unsigned section)
{
    unsigned t=song.sel<MS_TRACKS?song.sel:0,page=ms_pages.page[section],route=ms_pages.route[t];
    ms_part *p=&ms_fm1_pool.part[t];
    uint32_t sig=section|(page<<4)|(t<<8)|((uint32_t)ms_active_project<<12)|((uint32_t)(p->direct_slot<64)<<20)|(route<<21);
    unsigned full=ms_ui_draw_signature==UINT32_MAX||((sig^ms_ui_draw_signature)&0xfffu)!=0;
    if(full)lcd_fill(0,0,240,240,T_BG);
    ui.force=(uint8_t)full;
    if(full||sig!=ms_ui_draw_signature) {
    char top[32]="T1  SYNTH",right[20]="PROJECT -";
    top[1]=(char)('1'+t);
    if(p->direct_slot<64)str_cpy(top+4,"DIRECT",sizeof top-4);
    if(ms_active_project<4)right[8]=(char)('A'+ms_active_project);
    cv_begin(240,24,T_BG);
    cv_text(4,4,&AF_M,top,T_VALUE);
    cv_text_r(236,4,&AF_S,right,T_VALUE,T_BG);
    cv_blit(0,0);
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
            else fmt_int(val,c.value);
            v=val;
        }
        int32_t ratio=c.max>c.min?(c.value-c.min)*1000/(c.max-c.min):-1;
        if(c.kind==MS_BAR_BIPOLAR&&c.value==0)ratio=500;
        card_bip=c.kind==MS_BAR_BIPOLAR;
        draw_engine_grid_cell(k,c.label,v,c.unit,c.active?T_VALUE:T_DIM,ratio,k==ui.hot_col&&ui.hot_t,c.kind==MS_BAR_SELECTOR);
    }
    /* Only redraw the footer for a route change, not the whole screen. */
    unsigned matrix=section==MS_UI_LFO&&page==2;
    if(full||(matrix&&((sig^ms_ui_draw_signature)&(15u<<21)))) {
    /* Exactly the established MASHINA 18 px footer, at y=222. */
    const char *family=section==MS_UI_SEL?"SEL":section==MS_UI_ENV?"ENV":section==MS_UI_LFO?"LFO":"HOME";
    char pos[4]={(char)('1'+page),'/',(char)('0'+(section==MS_UI_HOME?2:ms_control_count(section))),0};
    cv_begin(240,18,T_BG);
    cv_rect(3,1,43,16,T_VALUE);cv_text_in(5,1,39,&AF_S,family,T_INK,T_VALUE);
    cv_rect(48,1,92,16,RGB(58,58,58));cv_text_in(54,1,80,&AF_S,ms_control_title(section,page),T_TEXT,RGB(58,58,58));
    if(matrix) {
        char mod[10]="MOD: ";fmt_int(mod+5,route+1);
        cv_rect(144,1,67,16,T_VALUE);
        cv_text_in(148,1,59,&AF_S,mod,T_INK,T_VALUE);
    }
    cv_text_r(237,1,&AF_S,pos,T_VALUE,T_BG);cv_blit(0,222);
    }
    ms_ui_draw_signature=sig;
    if(ui.hot_t)--ui.hot_t;
    ui.force=0;
}
