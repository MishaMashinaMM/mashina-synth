/* SPDX-License-Identifier: GPL-3.0-only */
/* Standalone dry waveform export. Source PATCH and projects stay intact. */
static ms_render_settings ms_render_cfg;
static uint8_t ms_render_open,ms_render_page,ms_render_armed,ms_render_initialized,ms_render_preview=MS_NONE;
static uint32_t ms_render_revision,ms_render_sig=UINT32_MAX;
static uint64_t ms_render_saved_locks;
static const char *ms_render_notice="";
static uint32_t oct_taps(uint32_t pressed,int here);
static void ms_render_invalidate(void){ms_render_sig=UINT32_MAX;ui.force=1;}
static void ms_render_lock_scan(void)
{
    ms_render_saved_locks=0;const ms_nor_io *io=ms_store_io();if(!io)return;
    for(unsigned i=0;i<MS_PROJECT_SLOTS;++i){
        uint32_t seq;int rc=ms_project_load_slot(io,i,&ms_save_scratch,&seq);
        if(rc<0){ms_render_saved_locks=UINT64_MAX;return;}if(rc!=1)continue;
        for(unsigned t=0;t<MS_TRACKS;++t){
            const ms_project_track *a=&ms_save_scratch.track[t];
            if(a->direct_slot<64)ms_render_saved_locks|=UINT64_C(1)<<a->direct_slot;
            if(a->direct_choice<64)ms_render_saved_locks|=UINT64_C(1)<<a->direct_choice;
            for(unsigned k=0;k<MS_PCM_OSCS;++k)if(a->configured&&a->recipe.osc[k].enabled&&a->recipe.osc[k].slot<64)
                ms_render_saved_locks|=UINT64_C(1)<<a->recipe.osc[k].slot;
        }
    }
}
static unsigned ms_render_check(ms_render_spec *spec,ms_space_info *info,const char **why)
{
    *info=(ms_space_info){0};*why="READY";
    const ms_part *a=&ms_fm1_pool.part[song.sel];
    if(!ms_render_build(&ms_render_cfg,spec)){*why="INVALID LOOP";return 0;}
    unsigned k=ms_render_cfg.destination;
    unsigned rc=ms_catalog_preflight_format(&ms_demo_catalog,&ms_fm1_pool,&ms_fm1_stream,k,spec->frames,spec->pcm8,info);
    if(!ms_store_authorized()){*why="WRITE LOCKED";return 0;}
    if(a->direct_slot<64){*why="SELECT SYNTH";return 0;}
    if(!a->configured||!a->plan.count){*why="EMPTY PATCH";return 0;}
    if(ms_render_saved_locks&(UINT64_C(1)<<k)){*why="SAVED REF";return 0;}
    if(rc==MS_CATALOG_IN_USE){*why="IN USE";return 0;}
    if(rc==MS_SPACE_FRAGMENTED){*why="FRAGMENTED";return 0;}
    if(rc!=MS_SPACE_OK){*why="NO SPACE";return 0;}
    if(ms_demo_catalog.bank.slot[k].data)*why="OCCUPIED";
    return 1;
}
static void ms_render_begin_ui(void)
{
    ms_render_spec spec;ms_space_info info;const char *why;ms_render_lock_scan();
    if(!ms_render_check(&spec,&info,&why)){ms_render_notice=why;ms_render_armed=0;ms_render_invalidate();return;}
    unsigned k=ms_render_cfg.destination;
    if(ms_demo_catalog.bank.slot[k].data&&!ms_render_armed){ms_render_armed=1;ms_render_notice="REPLACE? OCT+ CONFIRM";ms_render_invalidate();return;}
    ms_render_armed=0;ms_render_preview=MS_NONE;
    ms_name_copy(ms_demo_catalog.next_name,"RENDER T1");ms_demo_catalog.next_name[8]=(char)('1'+song.sel);
    ms_sample_begin();uint32_t irq=irq_save();int ok=ms_catalog_render_begin(&ms_demo_freezer,song.sel,k,&spec,1);irq_restore(irq);
    if(!ok){ms_name_copy(ms_demo_catalog.next_name,0);ms_sample_end();}
    ms_render_notice=ok?"RENDERING":"RENDER FAILED";++ms_render_revision;ms_render_invalidate();
}
static void ms_render_turn(unsigned k,int32_t steps)
{
    if(!steps||(ms_render_page&&k>=3)||(ms_render_page&&k<2&&!ms_render_cfg.loop))return;
    const ms_grain_control *d=&ms_render_controls[ms_render_page][k];
    int32_t lo=d->min,hi=d->max,v=ms_render_get(&ms_render_cfg,ms_render_page,k);
    if(ms_render_page&&k<2){
        if(!k)hi=(int32_t)ms_render_cfg.duration_ms-1;
        else {hi=(int32_t)(ms_render_cfg.duration_ms-ms_render_cfg.loop_start_ms-1)/2;if(hi>1000)hi=1000;}
    }
    int32_t step=ms_render_page?(k<2?10:1):k==1?10:1;
    int32_t delta=accel(EN_K1+k,steps,(hi-lo)/step)*step;
    if(ms_render_set(&ms_render_cfg,ms_render_page,k,clamp(v+delta,lo,hi))){
        ms_render_notice="";ms_render_armed=0;ms_render_preview=MS_NONE;ms_render_invalidate();
    }
}
static int ms_render_panel(uint32_t pressed)
{
    if(!ms_fm1_ready)return 0;
    unsigned play=1u<<panel.btn[B_PLAY],dn=1u<<panel.btn[B_OCTDN],up=1u<<panel.btn[B_OCTUP];
    if(!ms_render_open){
        if(!(pressed&play)||ui.menu||ui.layer||dlg_on()||name_on()||cm_ui_open||mac_latch)return 0;
        if(!ms_render_initialized){ms_render_default(&ms_render_cfg);
            for(unsigned k=0;k<64;++k)if(!ms_demo_catalog.bank.slot[k].data){ms_render_cfg.destination=(uint8_t)k;break;}
            ms_render_initialized=1;}
        ms_save_cancel();ms_render_lock_scan();ms_render_open=1;ms_render_armed=0;ms_render_notice="";
        song.grid=0;ms_render_invalidate();return 1;
    }
    unsigned oct=oct_taps(pressed,1);
    if(ms_fm1_stream.busy){
        if(oct&1){uint32_t irq=irq_save();ms_stream_cancel(&ms_fm1_stream,&ms_fm1_pool);irq_restore(irq);
            ms_name_copy(ms_demo_catalog.next_name,0);ms_sample_end();ms_render_notice="CANCELED";++ms_render_revision;ms_render_invalidate();}
        else {
            int rc=0;
            for(unsigned i=0;i<8&&!rc;++i)rc=ms_stream_step(&ms_fm1_stream,&ms_fm1_pool);
            if(rc){ms_name_copy(ms_demo_catalog.next_name,0);ms_sample_end();ms_render_notice=rc>0?"RENDER COMPLETE":"RENDER FAILED";
                ms_render_preview=rc>0?ms_render_cfg.destination:MS_NONE;++ms_render_revision;ms_render_invalidate();}
        }
        panel_enc(EN_ALGO);panel_enc(EN_SELECT);panel_enc(EN_PRESET);for(unsigned k=0;k<4;++k)panel_enc(EN_K1+k);
        return 1;
    }
    if(pressed&~(play|dn|up)){ms_render_open=0;ms_render_armed=0;ms_ui_return_redraw();return 0;}
    if(pressed&play){ms_render_open=0;ms_render_armed=0;ms_ui_return_redraw();return 1;}
    int32_t s=panel_enc(EN_ALGO);
    if(s){track_select((unsigned)clamp((int32_t)song.sel+s,0,MS_TRACKS-1));ms_render_armed=0;ms_render_notice="";ms_render_preview=MS_NONE;ms_render_invalidate();}
    s=panel_enc(EN_SELECT);if(s){ms_render_page=(uint8_t)clamp((int32_t)ms_render_page+s,0,1);ms_render_armed=0;ms_render_notice="";ms_render_invalidate();}
    panel_enc(EN_PRESET);
    for(unsigned k=0;k<4;++k)if((s=panel_enc(EN_K1+k)))ms_render_turn(k,s);
    if(oct&1){ms_render_armed=0;ms_render_notice="CANCELED";ms_render_invalidate();}
    else if(oct&2)ms_render_begin_ui();
    return 1;
}
static void ms_render_footer(const char *status)
{
    cv_begin(240,18,T_BG);
    cv_rect(3,1,43,16,T_VALUE);cv_text_in(5,1,39,&AF_S,"PLAY",T_INK,T_VALUE);
    cv_rect(48,1,92,16,RGB(58,58,58));cv_text_in(54,1,80,&AF_S,ms_render_page?"LOOP":"RENDER",T_TEXT,RGB(58,58,58));
    cv_text_in(143,1,69,&AF_X,status,T_VALUE,T_BG);cv_text_r(237,1,&AF_S,ms_render_page?"2/2":"1/2",T_VALUE,T_BG);cv_blit(0,222);
}
static void ms_render_wave(void)
{
    const ms_pcm_sample *a=&ms_demo_catalog.bank.slot[ms_render_cfg.destination];
    unsigned preview=ms_render_preview==ms_render_cfg.destination&&ms_pcm_valid(a);
    cv_begin(240,74,T_BG);
    cv_text(4,1,&AF_X,preview?"RENDERED WAVEFORM":"LOOP REGION - RENDER TO VIEW WAVE",T_TEXT);
    cv_rect(4,13,232,48,RGB(36,36,36));cv_line(4,37,235,37,T_DIM);
    if(preview)for(unsigned x=0;x<230;++x){
        uint32_t lo=(uint32_t)((uint64_t)x*a->frames/230),hi=(uint32_t)((uint64_t)(x+1)*a->frames/230);
        if(hi<=lo)hi=lo+1;if(hi>a->frames)hi=a->frames;
        int32_t mn=32767,mx=-32768;
        for(uint32_t i=lo;i<hi;++i){int32_t v=ms_pcm_at(a,i);if(v<mn)mn=v;if(v>mx)mx=v;}
        cv_line(5+x,37-mx*22/32768,5+x,37-mn*22/32768,T_VALUE);
    }
    if(ms_render_cfg.loop){
        unsigned start=5+229u*ms_render_cfg.loop_start_ms/ms_render_cfg.duration_ms;
        unsigned fade=229u*ms_render_cfg.crossfade_ms/ms_render_cfg.duration_ms;
        cv_rect(start,13,1,48,T_VALUE);if(fade)cv_rect(235-fade,58,fade,3,T_VALUE);
    }
    cv_text(4,63,&AF_X,"0 MS",T_DIM);char b[12];fmt_int(b,ms_render_cfg.duration_ms);cv_text_r(236,63,&AF_X,b,T_DIM,T_BG);
    cv_blit(0,34);
}
static void ms_render_draw(void)
{
    ms_stream *s=&ms_fm1_stream;
    unsigned progress=s->busy?(unsigned)(((uint64_t)s->written+s->verified)*100u/(2u*s->spec.frames)):0;
    ms_render_spec spec={0};ms_space_info info;const char *why;
    unsigned ok=ms_render_check(&spec,&info,&why);
    uint32_t sig=(song.sel+1u)|(ms_render_page<<3)|(s->busy<<4)|(ms_render_armed<<5)|(progress<<6);
    sig=sig*31u+ms_render_cfg.destination;sig=sig*31u+ms_render_cfg.duration_ms;sig=sig*31u+ms_render_cfg.quality;
    sig=sig*31u+ms_render_cfg.pcm8;sig=sig*31u+ms_render_cfg.loop;sig=sig*31u+ms_render_cfg.loop_start_ms;sig=sig*31u+ms_render_cfg.crossfade_ms;
    sig=sig*31u+info.free_now;sig=sig*31u+ms_render_revision;
    for(const char *p=ms_render_notice;*p;++p)sig=sig*31u+(uint8_t)*p;
    for(const char *p=why;*p;++p)sig=sig*31u+(uint8_t)*p;
    if(sig==ms_render_sig&&!ui.force)return;
    unsigned full=ms_render_sig==UINT32_MAX||ui.force;ms_render_sig=sig;
    if(full)lcd_fill(0,0,240,240,T_BG);ui.force=(uint8_t)full;
    char b[20],track[16]="T1  SYNTH";track[1]=(char)('1'+song.sel);
    if(ms_fm1_pool.part[song.sel].direct_slot<64)str_cpy(track+4,"DIRECT",sizeof track-4);
    cv_begin(240,27,T_BG);cv_text(4,0,&AF_M,track,T_VALUE);
    fmt_int(b,info.free_now*4u);str_cpy(b+str_len(b),"K FREE",sizeof b-str_len(b));cv_text_r(236,0,&AF_S,b,T_VALUE,T_BG);
    fmt_int(b,info.required*4u);str_cpy(b+str_len(b),ms_render_cfg.pcm8?"K REQUIRED / PCM8":"K REQUIRED / PCM16",sizeof b-str_len(b));cv_text(4,17,&AF_X,b,T_TEXT);
    cv_text_r(236,17,&AF_X,s->busy?"WRITING":ms_render_notice[0]?ms_render_notice:why,T_VALUE,T_BG);cv_blit(0,0);
    if(s->busy){
        cv_begin(240,74,T_BG);cv_text_in(0,6,240,&AF_M,s->written<s->spec.frames?"RENDERING":"VERIFYING",T_VALUE,T_BG);
        cv_rect(8,31,224,16,RGB(58,58,58));cv_rect(8,31,224u*progress/100u,16,T_VALUE);
        fmt_int(b,progress);str_cpy(b+str_len(b),"%",sizeof b-str_len(b));cv_text_in(0,52,240,&AF_S,b,T_TEXT,T_BG);cv_blit(0,72);
        ms_render_footer("OCT- CANCEL");
    } else if(!ms_render_page){
        for(unsigned k=0;k<4;++k){
            const ms_grain_control *d=&ms_render_controls[0][k];int32_t v=ms_render_get(&ms_render_cfg,0,k);
            const char *val=b,*unit="";int32_t ratio=(v-d->min)*1000/(d->max-d->min);
            if(!k){b[0]='S';b[1]=(char)('0'+v/10);b[2]=(char)('0'+v%10);b[3]=0;}
            else if(k==1){fmt_int(b,v);unit="ms";}
            else if(k==2){static const char *const rates[]={"11.025","22.05","44.1"};val=rates[v];unit="kHz";}
            else val=v?"ON":"OFF";
            card_bip=0;draw_engine_grid_cell(k,d->label,val,unit,T_VALUE,ratio,0,k==0||k==2,k==0||k==2);
        }
        ms_render_footer(ms_render_armed?"OCT+ YES":ok?"OCT+ RENDER":why);
    } else {
        ms_render_wave();cv_begin(240,74,T_BG);
        for(unsigned k=0;k<2;++k){
            unsigned x=4+k*120;
            cv_rect(x,3,112,62,RGB(36,36,36));cv_text(x+4,6,&AF_X,k?"K2 XFADE":"K1 LOOP START",T_TEXT);
            fmt_int(b,ms_render_get(&ms_render_cfg,1,k));str_cpy(b+str_len(b)," MS",sizeof b-str_len(b));
            cv_text_in(x+2,27,108,&AF_M,ms_render_cfg.loop?b:"OFF",ms_render_cfg.loop?T_VALUE:T_DIM,RGB(36,36,36));
        }cv_blit(0,110);
        cv_begin(240,34,T_BG);cv_text(4,0,&AF_X,"K3 FORMAT",T_TEXT);cv_text(4,12,&AF_M,ms_render_cfg.pcm8?"PCM8":"PCM16",T_VALUE);cv_text_r(236,12,&AF_X,ms_render_notice[0]?ms_render_notice:ok?"OCT+ RENDER":why,T_VALUE,T_BG);cv_blit(0,187);
        ms_render_footer(ms_render_armed?"OCT+ YES":ok?"OCT+ RENDER":why);
    }
    ui.force=0;
}
