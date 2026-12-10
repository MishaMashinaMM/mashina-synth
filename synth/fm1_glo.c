/* SPDX-License-Identifier: GPL-3.0-only */
/* GLO uses the same live mixer and effect state that the inherited mixer
 * actually consumes. All track indices are bounded by MS_TRACKS. */
enum { SG_MIX, SG_ZONES, SG_TUNING, SG_SENDS, SG_EQ, SG_PERF, SG_SYSTEM, SG_BT };
#if (defined(MASHINA_BLE_EXPERIMENT) && MASHINA_BLE_EXPERIMENT) || (defined(MASHINA_EMU_BLE) && MASHINA_EMU_BLE)
#define SG_COUNT 8
#else
#define SG_COUNT 7
#endif
static const char *const sg_titles[]={"MIXER","ZONES","TUNING","SENDS","EQ","PERFORMANCE","SYSTEM","BLUETOOTH"};
static const uint8_t sg_sends[]={P_DIST,P_CHOR,P_DLY,P_REV};
static uint32_t sg_page_cache=UINT32_MAX,sg_rows[MS_TRACKS];
static uint8_t sg_activity[MS_TRACKS];
static int32_t accel(uint32_t role,int32_t s,int32_t range);
static unsigned ms_glo_page(void)
{
    const char *n=PAGES[ui.page].title;
    if(str_eq(n,"ZONES"))return SG_ZONES;
    if(str_eq(n,"TUNING"))return SG_TUNING;
    if(str_eq(n,"SENDS"))return SG_SENDS;
    if(str_eq(n,"EQ"))return SG_EQ;
    if(str_eq(n,"GLOBAL"))return SG_PERF;
    if(str_eq(n,"SYSTEM"))return SG_SYSTEM;
    if(str_eq(n,"BLUETOOTH"))return SG_BT;
    return SG_MIX;
}
static void ms_glo_invalidate(void){sg_page_cache=UINT32_MAX;}
static int32_t ms_glo_value(unsigned page,unsigned t,unsigned k)
{
    if(t>=MS_TRACKS)return 0;
    if(page==SG_MIX&&k==4)return !trk[t].p[P_MUTE]&&!!midi_track_held(t); /* read-only ACT */
    if(k>=4)return 0;
    if(page==SG_MIX) return k==0?(int32_t)midi_live_channel(t):k==1?trk[t].p[P_LEVEL]:k==2?trk[t].p[P_PAN]:!trk[t].p[P_MUTE];
    if(page==SG_ZONES)return midi_zone[t][k];
    if(page==SG_TUNING)return k==0?midi_transpose[t]:k==1?midi_fine[t]:k==2?drum_track_delay[t]:midi_fixed_vel[t];
    if(page==SG_SENDS)return trk[t].p[sg_sends[k]];
    if(page==SG_EQ)return k<3?global_eq_gain[k]:global_eq_on;
    if(page==SG_PERF)return k==0?song.g[G_BPM]:k==1?song.g[G_TUNE]:k==2?(ms_local_mode==MS_LOCAL_SELECTED):song.g[G_ROUTE]==1;
    if(page==SG_SYSTEM)return k==0?(int32_t)load_get():k==1?!!audio_out_mono:k==2?!(ui_prefs&PREF_ACCEL_OFF):MS_TRACKS;
    return 0;
}
/* Capture into the project model when editing routing/mixer. The legacy
 * fields remain authoritative for the actual mixer/MIDI dispatch. */
static void ms_glo_sync_track(unsigned t)
{
    ms_part *p=&ms_fm1_pool.part[t];
    p->channel=midi_rx[t];p->low=midi_zone[t][0];p->high=midi_zone[t][1];
    p->vlow=midi_zone[t][2];p->vhigh=midi_zone[t][3];
    p->volume=(uint16_t)clamp((int32_t)LEVEL_Q12[trk[t].p[P_LEVEL]&127]*8,0,32768);
    p->pan=(int16_t)(trk[t].p[P_PAN]*512);p->enabled=!trk[t].p[P_MUTE];
}
/* Same state for the mixer and the held-GLO shortcuts. Do not disturb
 * sibling tracks, mixer volume, or shared effect tails. */
static void ms_glo_set_state(unsigned t,unsigned on)
{
    if(t>=MS_TRACKS)return;
    uint32_t irq=irq_save();
    trk[t].p[P_MUTE]=(int16_t)!on;
    if(!on){midi_forget_track(t);ms_fm1_stop(&trk[t]);}
    ms_glo_sync_track(t);
    irq_restore(irq);
}
static void ms_glo_turn(unsigned k,int32_t delta)
{
    unsigned page=ms_glo_page(),t=song.sel;
    if(t>=MS_TRACKS||k>=4||!delta||page==SG_BT)return;
    int32_t v=ms_glo_value(page,t,k),lo=0,hi=127;
    if(page==SG_MIX&&k==3){if(v!=(delta>0))ms_glo_set_state(t,delta>0);return;}
    if(page==SG_SYSTEM&&k==3)return; /* four tracks, not a CPU setting */
    if(page==SG_MIX){if(!k){lo=1;hi=16;}else if(k==2){lo=-64;hi=63;}}
    else if(page==SG_ZONES) {
        lo=k>=2?1:0;
        if(!(k&1))hi=midi_zone[t][k+1];else lo=midi_zone[t][k-1];
    } else if(page==SG_TUNING) {
        if(!k){lo=-36;hi=36;}else if(k==1){lo=-50;hi=50;}else if(k==2)hi=50;
    } else if(page==SG_EQ){lo=k<3?-15:0;hi=k<3?15:1;}
    else if(page==SG_PERF){lo=!k?40:k==1?-50:0;hi=!k?240:k==1?50:1;}
    else if(page==SG_SYSTEM)hi=k==0?2:1;
    int32_t next=clamp(v+accel(EN_K1+k,delta,hi-lo),lo,hi);
    if(next==v)return;
    uint32_t irq=irq_save();
    if(page==SG_MIX) {
        if(!k){midi_rx[t]=(uint8_t)next;midi_live_rx[t]=0;}
        else trk[t].p[k==1?P_LEVEL:P_PAN]=(int16_t)next;
    } else if(page==SG_ZONES)midi_zone[t][k]=(uint8_t)next;
    else if(page==SG_TUNING) {
        if(!k)midi_transpose[t]=(int8_t)next;
        else if(k==1)midi_fine[t]=(int8_t)next;
        else if(k==2)drum_track_delay[t]=(uint8_t)next;
        else midi_fixed_vel[t]=(uint8_t)next;
    } else if(page==SG_SENDS)trk[t].p[sg_sends[k]]=(int16_t)next;
    else if(page==SG_EQ){if(k<3)global_eq_gain[k]=(int16_t)next;else global_eq_on=(int16_t)next;}
    else if(page==SG_PERF) {
        if(!k)song.g[G_BPM]=(int16_t)next;
        else if(k==1)song.g[G_TUNE]=(int16_t)next;
        else if(k==2)ms_local_mode=next?MS_LOCAL_SELECTED:MS_LOCAL_ALL;
        else song.g[G_ROUTE]=(int16_t)next;
    } else if(page==SG_SYSTEM) {
        if(!k)load_put((uint32_t)next);
        else if(k==1)audio_out_mono=(uint8_t)next;
        else if(next)ui_prefs&=(uint8_t)~PREF_ACCEL_OFF;else ui_prefs|=PREF_ACCEL_OFF;
    }
    if(page<=SG_SENDS)ms_glo_sync_track(t);
    irq_restore(irq);
    if(page==SG_SYSTEM)ms_device_pref_changed();
    ui.hot_col=(uint8_t)k;ui.hot_t=40;
}
static void ms_glo_footer(unsigned page)
{ms_footer("GLO",sg_titles[page],"",0,page,SG_COUNT);}
static void ms_glo_table(unsigned page,unsigned full)
{
    static const char *const labels[4][4]={{"MIDI","VOL","PAN","STATE"},{"MIN","MAX","VMN","VMX"},{"TRN","FINE","DLY","VEL"},{"DIST","CHOR","DLY","REV"}};
    static const int16_t centers[4]={91,132,173,214};
    static const int16_t mix_x[4]={50,84,118,152},mix_w[4]={34,34,34,54};
    if(full) {
        cv_begin(240,42,T_BG);
        cv_text(4,2,&AF_M,"TRACKS",T_VALUE);
        cv_text_r(236,2,&AF_S,"ALGORITHM",T_TEXT,T_BG);
        for(unsigned k=0;k<4;++k)cv_text_in(page==SG_MIX?mix_x[k]:centers[k]-20,25,page==SG_MIX?mix_w[k]:40,&AF_S,labels[page][k],T_TEXT,T_BG);
        if(page==SG_MIX)cv_text_in(206,25,34,&AF_S,"ACT",T_TEXT,T_BG);
        cv_text(4,25,&AF_S,"TRK",T_TEXT);cv_blit(0,0);
        cv_begin(240,24,T_BG);
        for(unsigned k=0;k<4;++k){char b[3]={'K',(char)('1'+k),0};cv_text_in(page==SG_MIX?mix_x[k]:centers[k]-20,4,page==SG_MIX?mix_w[k]:40,&AF_S,b,T_DIM,T_BG);}
        if(page==SG_MIX)cv_text_in(206,4,34,&AF_S,"-",T_DIM,T_BG);
        cv_blit(0,198);
    }
    for(unsigned t=0;t<MS_TRACKS;++t) {
        int32_t v[4];uint32_t selected=t==song.sel,direct=ms_fm1_pool.part[t].direct_slot<64,mute=!!trk[t].p[P_MUTE];
        uint32_t sig=1u+selected+2u*direct+4u*mute;
        for(unsigned k=0;k<4;++k){v[k]=ms_glo_value(page,t,k);sig=(sig^(uint32_t)v[k])*16777619u;}
        unsigned act=page==SG_MIX?(unsigned)ms_glo_value(page,t,4):0;
        uint16_t bg=selected?T_VALUE:t&1?RGB(23,23,23):RGB(36,36,36),ink=selected?T_INK:T_VALUE,tc=mute?(selected?RGB(100,85,0):T_DIM):selected?T_INK:T_TEXT;
        if(!full&&sg_rows[t]==sig){
            if(page==SG_MIX&&sg_activity[t]!=act){
                cv_begin(34,38,bg);mixer_midi_activity_dot(17,18,act);cv_blit(206,42+t*39);
                sg_activity[t]=(uint8_t)act;
            }
            continue;
        }
        sg_rows[t]=sig;sg_activity[t]=(uint8_t)act;
        cv_begin(240,38,bg);
        char tr[4]={'T',(char)('1'+t),0};cv_text(4,3,&AF_M,tr,tc);
        cv_text(4,21,&AF_X,mute&&page!=SG_MIX?"MUTE":direct?"DIRECT":"SYNTH",tc);
        for(unsigned k=0;k<4;++k) {
            char b[12];const char *value=b;
            if(page==SG_MIX&&k==3)value=v[k]?"ON":"MUTE";
            else if(page==SG_ZONES&&k<2)note_name(b,v[k]);
            else if(page==SG_TUNING&&k==3&&!v[k])value="OFF";
            else if((page==SG_TUNING&&k<2)||(page==SG_MIX&&k==2)) {
                if(v[k]>0){b[0]='+';fmt_int(b+1,v[k]);}else fmt_int(b,v[k]);
            } else fmt_int(b,v[k]);
            cv_text_in(page==SG_MIX?mix_x[k]:centers[k]-20,9,page==SG_MIX?mix_w[k]:40,&AF_M,value,ink,bg);
        }
        if(page==SG_MIX)mixer_midi_activity_dot(223,18,act);
        cv_blit(0,42+t*39);
    }
}
static void ms_glo_columns(unsigned page)
{
    static const char *const eq[]={"LOW","MID","HIGH","EQ"};
    static const char *const perf[]={"BPM","TUNE","KEYS","MIDI"};
    static const char *const system[]={"LOAD","AUDIO OUT","SPEEDUP","TRACKS"};
    static const char *const load[]={"ECO","LITE","FULL"};
    for(unsigned k=0;k<4;++k) {
        const char *label=page==SG_EQ?eq[k]:page==SG_PERF?perf[k]:system[k];
        const char *unit="",*v=0;char buf[12];int32_t value=ms_glo_value(page,song.sel,k),lo=0,hi=1;
        unsigned bipolar=0,named=0,active=1;
        if(page==SG_EQ) {
            if(k<3){lo=-15;hi=15;unit="dB";bipolar=1;}
            else {v=value?"ON":"OFF";named=1;}
        } else if(page==SG_PERF) {
            if(!k){lo=40;hi=240;}
            else if(k==1){lo=-50;hi=50;unit="ct";bipolar=1;}
            else {v=k==2?(value?"SEL":"ALL"):(value?"SEL":"CH");named=1;}
        } else {
            named=1;
            if(!k){hi=2;v=load[clamp(value,0,2)];}
            else if(k==1)v=value?"MONO":"STEREO";
            else if(k==2)v=value?"ON":"OFF";
            else {active=0;named=0;}
        }
        if(!v){fmt_int(buf,value);v=buf;}
        int32_t ratio=active?(value-lo)*1000/(hi-lo):-1;
        card_bip=(uint8_t)bipolar;
        draw_engine_grid_cell(k,label,v,unit,active?T_VALUE:T_DIM,ratio,ui.hot_t&&ui.hot_col==k,named,0);
    }
}
static void ms_glo_draw(void)
{
    unsigned page=ms_glo_page(),full=sg_page_cache!=page;
    /* Full-page redraw only on entering/changing page. Track selection and
     * note activity update row hashes, not the whole LCD. */
    if(full)lcd_fill(0,0,240,240,T_BG);
    ui.force=(uint8_t)full;ms_glo_footer(page);
    if(page<SG_EQ)ms_glo_table(page,full);
    else {
        if(full){cv_begin(240,24,T_BG);cv_text(4,4,&AF_M,"GLOBAL",T_VALUE);cv_blit(0,0);}
        ms_glo_columns(page);
    }
    sg_page_cache=page;ui.force=0;if(ui.hot_t)--ui.hot_t;
}
