/* SPDX-License-Identifier: GPL-3.0-only */
/* Shared live project state. IDs are explicit and ordered; disk format is
 * independent of inherited enum values. No legacy storage operations. */
static const uint8_t ms_arp_ids[8]={P_AMODE,P_ARATE,P_AOCT,P_AGATE,P_ASWING,P_APROB,P_AHOLD,P_AORDER};
_Static_assert(sizeof ms_track_fx_ids==MS_PROJECT_FX,"track FX layout");
_Static_assert(sizeof ms_global_ids==MS_PROJECT_GLOBAL,"global layout");
static ms_project ms_save_scratch;
enum { SA_NONE,SA_LOAD,SA_ERASE,SA_SAVE,SA_TRACK,SA_PATCH,SA_PROJECT,SA_COPY };
static uint8_t ms_save_slot,ms_save_action,ms_save_src,ms_save_dest,ms_save_mask;
static const char *ms_save_notice="";
static uint32_t ms_save_sig=UINT32_MAX;
static uint8_t ms_save_view=255;
static uint32_t ms_save_regions[10];
static int ms_save_region(unsigned k,uint32_t sig,unsigned full)
{if(!full&&ms_save_regions[k]==sig)return 0;ms_save_regions[k]=sig;return 1;}
static unsigned ms_save_on(void){return ms_fm1_ready&&!ui.home&&!ui.menu&&!ui.layer&&!name_on()&&!dlg_on()&&PAGES[ui.page].fam==FAM_SAVE;}
static unsigned ms_save_tools(void){return str_eq(PAGES[ui.page].title,"TOOLS");}
static void ms_save_invalidate(void){ms_save_sig=UINT32_MAX;}
static void ms_save_refresh(void)
{
    unsigned mask=0;const ms_nor_io *io=ms_store_io();
    ms_save_mask=(uint8_t)(io&&ms_project_presence(io,&mask)?mask:0);
    ms_save_invalidate();
}
static void ms_runtime_track_defaults(ms_project_track *t,unsigned i)
{
    ms_project_track_default(t,i);
    t->mixer_level=(uint8_t)TP[P_LEVEL].def;
    for(unsigned k=0;k<MS_PROJECT_FX;++k)t->fx[k]=(int8_t)TP[ms_track_fx_ids[k]].def;
}
static void ms_runtime_defaults(ms_project *p)
{
    ms_project_default(p);p->runtime_valid=1;
    for(unsigned t=0;t<MS_TRACKS;++t)ms_runtime_track_defaults(&p->track[t],t);
    for(unsigned k=0;k<MS_PROJECT_GLOBAL;++k)p->global[k]=GP[ms_global_ids[k]].def;
}
static int ms_runtime_capture(ms_project *p)
{
    for(unsigned t=0;t<MS_TRACKS;++t)ms_glo_sync_track(t);
    if(!ms_project_capture(p,&ms_fm1_pool,&ms_demo_catalog,song.sel,ms_local_mode==MS_LOCAL_ALL))return 0;
    p->runtime_valid=1;p->eq_on=!!global_eq_on;
    p->macro_count=cm_count;memcpy(p->macro,cm_rows,sizeof p->macro);
    for(unsigned i=0;i<3;++i)p->eq[i]=(int8_t)global_eq_gain[i];
    for(unsigned k=0;k<MS_PROJECT_GLOBAL;++k)p->global[k]=song.g[ms_global_ids[k]];
    for(unsigned t=0;t<MS_TRACKS;++t){ms_project_track *a=&p->track[t];
        a->mixer_level=(uint8_t)trk[t].p[P_LEVEL];a->transpose=midi_transpose[t];a->fine=midi_fine[t];
        a->delay=drum_track_delay[t];a->velocity=midi_fixed_vel[t];
        for(unsigned k=0;k<MS_PROJECT_FX;++k)a->fx[k]=(int8_t)trk[t].p[ms_track_fx_ids[k]];
        for(unsigned k=0;k<8;++k)a->arp[k]=(uint8_t)trk[t].p[ms_arp_ids[k]];
    }
    return 1;
}
static int ms_runtime_preflight(const ms_project *p)
{
    if(!ms_project_preflight(p,&ms_fm1_pool,&ms_demo_catalog))return 0;
    if(p->runtime_valid){
        for(unsigned k=0;k<MS_PROJECT_GLOBAL;++k){const param_desc_t *d=&GP[ms_global_ids[k]];
            if(p->global[k]<d->min||p->global[k]>d->max)return 0;}
        for(unsigned t=0;t<MS_TRACKS;++t)for(unsigned k=0;k<MS_PROJECT_FX;++k){const param_desc_t *d=&TP[ms_track_fx_ids[k]];
            if(p->track[t].fx[k]<d->min||p->track[t].fx[k]>d->max)return 0;}
    }
    return 1;
}
static void ms_runtime_sync_track(const ms_project_track *a,unsigned t,unsigned runtime)
{
    trk[t].p[P_MUTE]=!a->enabled;midi_rx[t]=a->channel;midi_live_rx[t]=0;
    midi_zone[t][0]=a->low;midi_zone[t][1]=a->high;midi_zone[t][2]=a->vlow;midi_zone[t][3]=a->vhigh;
    int32_t best=a->mixer_level;
    if(!runtime){int32_t goal=a->volume/8,diff=INT32_MAX;best=0;
        for(unsigned i=0;i<128;++i){int32_t d=(int32_t)LEVEL_Q12[i]-goal;if(d<0)d=-d;if(d<diff){diff=d;best=i;}}}
    trk[t].p[P_LEVEL]=(int16_t)best;trk[t].p[P_PAN]=(int16_t)clamp(a->pan/512,-64,63);
    midi_transpose[t]=a->transpose;midi_fine[t]=a->fine;drum_track_delay[t]=a->delay;midi_fixed_vel[t]=a->velocity;
    for(unsigned k=0;k<MS_PROJECT_FX;++k)trk[t].p[ms_track_fx_ids[k]]=runtime?a->fx[k]:TP[ms_track_fx_ids[k]].def;
    for(unsigned k=0;k<8;++k)trk[t].p[ms_arp_ids[k]]=a->arp[k];
}
static void ms_runtime_sync(const ms_project *p)
{
    song.sel=p->selected;ms_local_mode=p->local_all?MS_LOCAL_ALL:MS_LOCAL_SELECTED;
    for(unsigned t=0;t<MS_TRACKS;++t)ms_runtime_sync_track(&p->track[t],t,p->runtime_valid);
    for(unsigned k=0;k<MS_PROJECT_GLOBAL;++k)song.g[ms_global_ids[k]]=p->runtime_valid?p->global[k]:GP[ms_global_ids[k]].def;
    for(unsigned k=0;k<3;++k)global_eq_gain[k]=p->eq[k];
    global_eq_on=p->eq_on;
    cm_count=p->macro_count;memcpy(cm_rows,p->macro,sizeof cm_rows);
    cm_pick=cm_wait=cm_delete=cm_ui_open=0;
}
static void ms_runtime_stop(unsigned t)
{midi_forget_track(t);ms_fm1_stop(&trk[t]);}
static void ms_runtime_stop_all(void)
{
    for(unsigned t=0;t<MS_TRACKS;++t)ms_runtime_stop(t);
    midi_live_split_reset();
}
/* All sample/reference changes share one hard-silence barrier.
 * Physical flash writes remain locked; browser operations are serialized. */
static void ms_sample_panic_locked(void)
{
    ms_audition_stop();ms_pool_panic(&ms_fm1_pool);mo_flush_of((1u<<NTRK)-1u);
    for(unsigned t=0;t<MS_TRACKS;++t){midi_silence_track(t);ms_fm1_stop(&trk[t]);}
    for(unsigned i=0;i<MIDI_STATE_CHANNELS;++i){midi_ch[i].pedal=0;midi_ch[i].targets=0;}
    mi_r=mi_w;kb_prev=fm1_in.notes;memset(kb_note,KB_SILENT,sizeof kb_note);
    panic_req=panic_all_req=0;fx_clear_audio(CTL);
}
static void ms_sample_begin(void)
{
    uint32_t irq=irq_save();ms_sample_changing=1;ms_sample_panic_locked();irq_restore(irq);
}
static void ms_sample_end(void)
{
    uint32_t irq=irq_save();
    for(unsigned t=0;t<MS_TRACKS;++t){midi_forget_track(t);ms_fm1_stop(&trk[t]);}
    for(unsigned i=0;i<MIDI_STATE_CHANNELS;++i){midi_ch[i].pedal=0;midi_ch[i].targets=0;}
    mi_r=mi_w;kb_prev=fm1_in.notes;ms_sample_changing=0;irq_restore(irq);ui.force=1;
}
static int ms_sample_revalidate(void)
{
    int ok=1;
    for(unsigned t=0;t<MS_TRACKS;++t){
        ms_part *a=&ms_fm1_pool.part[t];a->cache=0;
        ms_fm1_stream.cache[t].valid=0;
        if(a->configured&&!ms_pool_edit_patch(&ms_fm1_pool,t,&a->recipe)){a->plan=(ms_plan){0};ok=0;}
    }
    return ok;
}
static int ms_runtime_apply(const ms_project *p)
{
    ms_sample_begin();int ok=ms_runtime_preflight(p);
    if(ok){
        uint32_t irq=irq_save();
        ok=ms_project_apply_prechecked(p,&ms_fm1_pool,&ms_demo_catalog);
        if(ok){ms_runtime_sync(p);midi_live_split_reset();}
        irq_restore(irq);
    }
    ms_sample_end();return ok;
}
static int ms_hw_recall(unsigned slot)
{
    const ms_nor_io *io=ms_store_io();uint32_t seq;
    if(!ms_fm1_ready||!io||slot>=4||ms_fm1_stream.busy)return 2;
    int rc=ms_project_load_slot(io,slot,&ms_save_scratch,&seq);
    if(rc!=1)return rc==0?1:2;
    if(!ms_runtime_apply(&ms_save_scratch))return 2;
    ms_active_project=(uint8_t)slot;ms_save_slot=(uint8_t)slot;ms_save_action=SA_NONE;
    if(ms_last_project!=slot){ms_last_project=(uint8_t)slot;ms_device_pref_changed();}
    ms_save_invalidate();return 0;
}
static void ms_save_cancel(void){ms_save_action=SA_NONE;ms_save_notice="";ms_save_invalidate();}
static void ms_save_turn(unsigned k,int32_t delta)
{
    if(!delta||k>=4)return;
    if(ms_save_action>=SA_TRACK&&ms_save_src!=song.sel)ms_save_action=SA_NONE;
    ms_save_notice="";ms_save_src=song.sel;
    if(!ms_save_tools()) {
        if(!k){ms_save_slot=(uint8_t)clamp((int32_t)ms_save_slot+delta,0,3);ms_save_action=SA_NONE;}
        else ms_save_action=(uint8_t)(SA_LOAD+k-1);
    } else if(k<3)ms_save_action=(uint8_t)(SA_TRACK+k);
    else {
        unsigned t=song.sel;
        int32_t pos=ms_save_action==SA_COPY&&ms_save_dest!=t?ms_save_dest-(ms_save_dest>t): -1;
        if(pos<0)pos=delta>0?0:2;else pos=clamp(pos+(delta>0?1:-1),0,2);
        ms_save_dest=(uint8_t)(pos+(pos>=(int32_t)t));ms_save_action=SA_COPY;
    }
    ms_save_invalidate();
}
static void ms_save_oct(unsigned oct)
{
    if(oct&1){ms_save_cancel();return;}
    unsigned action=ms_save_action,t=ms_save_src;ms_save_action=SA_NONE;
    if(!(oct&2)||!action||ms_fm1_stream.busy){ms_save_invalidate();return;}
    if(action>=SA_TRACK&&song.sel!=t){ms_save_notice="SOURCE CHANGED";ms_save_invalidate();return;}
    const ms_nor_io *io=ms_store_io();uint32_t seq;int ok=0;
    if(action==SA_LOAD){unsigned rc=ms_hw_recall(ms_save_slot);ms_save_notice=rc==0?"LOADED":rc==1?"EMPTY SLOT":"LOAD FAILED";ms_save_invalidate();return;}
    if(action==SA_SAVE||action==SA_ERASE){
        if(!io||!ms_store_authorized()){ms_save_notice="WRITE LOCKED";ms_save_invalidate();return;}
        if(action==SA_SAVE&&(!ms_runtime_capture(&ms_save_scratch)||!ms_runtime_preflight(&ms_save_scratch))){ms_save_notice="INVALID PROJECT";ms_save_invalidate();return;}
        uint32_t irq=irq_save();ms_runtime_stop_all();irq_restore(irq);
        ok=action==SA_SAVE?ms_project_save_slot(io,ms_save_slot,&ms_save_scratch,1,&seq):ms_project_erase_slot(io,ms_save_slot,1,&seq);
        if(ok&&action==SA_SAVE){ms_active_project=ms_last_project=ms_save_slot;ms_device_pref_changed();}
        if(ok&&action==SA_ERASE){if(ms_active_project==ms_save_slot)ms_active_project=MS_NONE;
            if(ms_last_project==ms_save_slot){ms_last_project=MS_NONE;ms_device_pref_changed();}}
        ms_save_refresh();ms_save_notice=ok?(action==SA_SAVE?"SAVED":"ERASED"):"WRITE FAILED";
    } else if(action==SA_PROJECT) {
        ms_runtime_defaults(&ms_save_scratch);ok=ms_runtime_apply(&ms_save_scratch);
        if(ok){ms_active_project=MS_NONE;ms_pages=(ms_control_pages){0};}
        ms_save_notice=ok?"PROJECT RESET":"RESET FAILED";
    } else {
        if(!ms_runtime_capture(&ms_save_scratch)){ms_save_notice="INVALID PROJECT";ms_save_invalidate();return;}
        unsigned dest=t;
        if(action==SA_TRACK)ms_runtime_track_defaults(&ms_save_scratch.track[t],t);
        else if(action==SA_PATCH){ms_project_track *a=&ms_save_scratch.track[t];a->recipe=(ms_recipe){0};a->configured=1;
            ms_adsr_default(&a->adsr);a->live=(ms_live){32768,32768,512,64};}
        else if(action==SA_COPY){dest=ms_save_dest;if(dest>=MS_TRACKS||dest==t){ms_save_invalidate();return;}
            ms_save_scratch.track[dest]=ms_save_scratch.track[t];}
        if(ms_runtime_preflight(&ms_save_scratch)){
            ms_sample_begin();uint32_t irq=irq_save();
            ok=ms_project_track_apply_prechecked(&ms_save_scratch.track[dest],&ms_fm1_pool,dest);
            if(ok)ms_runtime_sync_track(&ms_save_scratch.track[dest],dest,1);
            irq_restore(irq);ms_sample_end();
            if(ok){ms_pages.edit_target[dest]=0;ms_pages.route[dest]=0;
                for(unsigned k=0;k<MS_EDIT_TARGETS;++k)ms_pages.edit_page[dest][k]=0;}
        }
        ms_save_notice=ok?(action==SA_COPY?"TRACK COPIED":"RESET COMPLETE"):"ACTION FAILED";
    }
    ms_save_invalidate();
}
static void ms_save_draw(void)
{
    unsigned tools=ms_save_tools();
    if(ms_save_action>=SA_TRACK&&ms_save_src!=song.sel)ms_save_cancel();
    if(ms_save_sig==UINT32_MAX&& !tools && !ms_save_action) {
        unsigned mask=0;const ms_nor_io *io=ms_store_io();if(io&&ms_project_presence(io,&mask))ms_save_mask=(uint8_t)mask;
    }
    uint32_t sig=tools|(ms_save_slot<<1)|(ms_save_action<<3)|(ms_save_dest<<6)|(song.sel<<8)|(ms_save_mask<<10)|(ms_active_project<<14);
    for(const char *p=ms_save_notice;*p;++p)sig=sig*31u+(uint8_t)*p;
    if(sig==ms_save_sig&&!ui.force)return;
    unsigned full=ms_save_view!=tools;ms_save_view=(uint8_t)tools;
    ms_save_sig=sig;if(full)lcd_fill(0,0,240,240,T_BG);ui.force=(uint8_t)full;
    if(ms_save_region(0,song.sel,full)){
    cv_begin(240,36,T_BG);cv_text(4,4,&AF_M,tools?"TOOLS":"PROJECTS A-D",T_VALUE);
    char tr[4]={'T',(char)('1'+song.sel),0};cv_text_r(236,4,&AF_M,tr,T_VALUE,T_BG);cv_blit(0,0);}
    if(!tools){
        for(unsigned i=0;i<4;++i){if(!ms_save_region(1+i,(i==ms_save_slot)+2u*!!(ms_save_mask&(1u<<i))+4u*(ms_active_project==i),full))continue;uint16_t bg=i==ms_save_slot?T_VALUE:RGB(36,36,36),ink=i==ms_save_slot?T_INK:T_TEXT;
            cv_begin(54,48,bg);char b[2]={(char)('A'+i),0};cv_text(5,3,&AF_M,b,ink);
            cv_text(5,25,&AF_S,ms_save_mask&(1u<<i)?"SAVED":"EMPTY",ink);if(ms_active_project==i)cv_rect(44,6,5,5,ink);cv_blit(3+i*60,39);}
    } else if(full) {
        cv_begin(240,48,T_BG);cv_text(4,3,&AF_S,"RESET / COPY WORKING TRACKS",T_TEXT);
        cv_text(4,25,&AF_S,"SAMPLES AND SAVED SLOTS STAY",T_DIM);cv_blit(0,39);
    }
    static const char *const normal[]={"SLOT","LOAD","ERASE","SAVE"};
    static const char *const tool[]={"INIT TRACK","INIT PATCH","INIT PROJECT","COPY TRACK"};
    for(unsigned k=0;k<4;++k) {
        unsigned a=tools?SA_TRACK+k:k?SA_LOAD+k-1:0,sel=a&&a==ms_save_action;
        if(!ms_save_region(5+k,sel+2u*(tools&&k==3&&sel?ms_save_dest:0),full))continue;
        uint16_t bg=sel?T_VALUE:RGB(36,36,36),ink=sel?T_INK:T_TEXT;
        cv_begin(116,36,bg);char key[3]={'K',(char)('1'+k),0};
        cv_text(4,1,&AF_X,key,ink);cv_text(4,14,&AF_S,tools?tool[k]:normal[k],ink);
        if(tools&&k==3&&sel){char b[4]={'T',(char)('1'+ms_save_dest),0};cv_text_r(112,1,&AF_S,b,ink,bg);}
        cv_blit(2+(k&1)*120,93+(k/2)*40);
    }
    uint32_t notice=str_hash(ms_save_action|(ms_save_slot<<4)|(ms_save_src<<8)|(ms_save_dest<<12),ms_save_notice);
    if(ms_save_region(9,notice,full)){
    cv_begin(240,46,T_BG);
    const char *msg=ms_save_notice[0]?ms_save_notice:ms_save_action?"OCT+ CONFIRM   OCT- CANCEL":"TURN KNOB TO SELECT ACTION";
    cv_text(4,3,&AF_S,msg,T_VALUE);
    if(ms_save_action==SA_COPY){char s[14]="T1 TO T2";s[1]=(char)('1'+ms_save_src);s[7]=(char)('1'+ms_save_dest);cv_text(4,22,&AF_M,s,T_TEXT);}
    else if(!tools&&ms_save_action){char b[10]="SLOT A";b[5]=(char)('A'+ms_save_slot);cv_text(4,22,&AF_M,b,T_TEXT);}
    else if(tools&&ms_save_action)cv_text(4,22,&AF_S,"WORKING STATE ONLY",T_TEXT);
    cv_blit(0,176);}
    ms_footer("SAVE",tools?"TOOLS":"PROJECT","",0,tools,2);ui.force=0;
}
