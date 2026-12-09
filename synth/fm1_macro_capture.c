/* SPDX-License-Identifier: GPL-3.0-only */
/* REC capture consumes the chosen detent; it never changes the sound. */
static void ms_macro_capture_ui(unsigned sec,unsigned k)
{
    unsigned t=song.sel,type=0,id=0;
    if(t>=MS_TRACKS||cm_count>=MS_MACROS)return;
    if(sec==MS_UI_HOME){if(ms_ui_page(sec,t)){type=MS_MC_OSC;id=k*4+1;}else{type=MS_MC_HOME;id=k;}}
    else if(sec==MS_UI_ENV){type=MS_MC_ENV;id=ms_ui_page(sec,t)*4+k;}
    else if(sec==MS_UI_LFO){unsigned page=ms_ui_page(sec,t);type=MS_MC_LFO;id=page*64+(page==2?ms_pages.route[t]*4:0)+k;}
    else if(sec==MS_UI_EDIT){
        unsigned page=ms_ui_page(sec,t),target=ms_pages.edit_target[t];
        if(target==MS_EDIT_PATCH){type=MS_MC_PATCH;id=page*64+k;}
        else {unsigned mode=ms_fm1_pool.part[t].recipe.wave[target].mode;
            type=!page?MS_MC_OSC:mode==MS_MODE_TABLE?MS_MC_TABLE:mode==MS_MODE_GRAIN?MS_MC_GRAIN:0;
            id=page*64+target*4+k;}
    }else if(sec==MS_UI_GLO){
        unsigned page=ms_glo_page();
        if(page==SG_MIX&&k>0&&k<3){type=MS_MC_MIX;id=k-1;}
        else if(page==SG_SENDS){type=MS_MC_TRACK_FX;id=k;}
        else if(page==SG_EQ&&k<3){type=MS_MC_EQ;id=k;}
    }else if(!ui.home&&!ui.menu&&PAGES[ui.page].fam==FAM_FX){
        int16_t *vp=0;const param_desc_t *d=page_desc(cur_page(),k,&vp);
        if(d&&vp){
            for(unsigned i=0;i<sizeof ms_track_fx_ids;++i)if(vp==&trk[t].p[ms_track_fx_ids[i]]){type=MS_MC_TRACK_FX;id=i;break;}
            for(unsigned i=0;i<sizeof ms_global_ids;++i)if(vp==&song.g[ms_global_ids[i]]){type=MS_MC_GLOBAL_FX;id=i;break;}
        }
    }
    ms_control_cell c;
    if(!type||!ms_macro_get(t,type,id,&c)){ui_message("NOT A MACRO TARGET");return;}
    uint32_t irq=irq_save();uint8_t *r=cm_rows[cm_count];
    r[0]=cm_heard_cc;r[1]=(uint8_t)((t<<4)|cm_heard_ch);r[2]=(uint8_t)type;r[3]=(uint8_t)id;
    r[4]=MS_MC_ON;r[5]=0;r[6]=127;cm_pick=cm_count++;
    cm_wait=cm_delete=0;cm_ui_open=1;cm_settle=1;cm_settle_ms=fm1_ms;irq_restore(irq);
    ui.force=1;ui_message("MACRO ADDED");
}
