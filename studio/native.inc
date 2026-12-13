/* STUDIO native adapter, included after inherited HAL/audio/project code.
 * Main loop owns UI, storage, recording and transport. ISR owns voices.
 * SPSC queue carries already-transposed note events. Never call flash or
 * storage code in audio interrupt; old sequencer/input consumers bypassed.
 * This first linked audit is not an installer or hardware validation.
 */
#define STUDIO_FREESTANDING 1
#include "../../studio/app.h"
#define SC_EXTERNAL_EVENTS 1
#include "../../studio/ram_clock.h"
#define SQ_EXTERNAL_EVENTS 1
#define SQ_PUBLISH() RING_PUBLISH()
#include "../../studio/song_clock.h"
#include "../../studio/rec_clock.h"
#define SN_TIMING_ERROR (-99)
#define SN_BASE 0x97000u
#define SN_END 0xE0000u
#define SN_Q 256u
#define SN_LIVE 64u
#define SN_STRIP 16u
_Static_assert(SN_END-SN_BASE==SS_PHYS*SS_PAGE,"STUDIO data region");
_Static_assert(CV_MAX>=240u*SN_STRIP,"LCD strip scratch");
static ss_store sn_store __attribute__((section(".pool")));
static sa_app sn_app __attribute__((section(".pool")));
static ss_index_entry sn_index[768] __attribute__((section(".pool")));
/* The second motif event image and song/backing event queue cannot run
 * concurrently. Share just their payload, not live scheduler metadata. */
static sc_event sn_ram_events[SC_CAP*2u] __attribute__((section(".pool")));
static union {sc_event motif[SC_CAP*2u];sq_event song[SQ_CAP];} sn_transport_events __attribute__((section(".pool")));
static sc_clock sn_ram[2];
static sq_clock sn_song;
_Static_assert(sizeof sn_transport_events==8192u,"shared transport payload");
static rc_clock sn_rec_clock;
static volatile uint8_t sn_rec_on;
static uint8_t sn_rec_back;
static void sn_record_cancel(void);
static uint8_t sn_song_gate[6][128];
static volatile uint8_t sn_song_release;
static uint32_t sn_song_faults,sn_diag_serial,sn_diag_kills,sn_diag_late;
static volatile uint8_t sn_ram_active,sn_ram_pending=2;
static uint32_t sn_ram_revision;
static volatile uint8_t sn_ram_on,sn_ram_release;
static volatile uint16_t sn_ram_tick;
static uint8_t sn_ram_gate[128],sn_ram_gate_track;
static uint32_t sn_ram_serial,sn_ticks,sn_tick_rem;
typedef struct {uint8_t t,ch,p,v,send;} sn_event;
static sn_event sn_q[SN_Q];
static volatile uint16_t sn_w,sn_r;
static volatile uint8_t sn_panic,sn_over;
static uint8_t sn_gate[6][128],sn_out[16][128];
static volatile uint8_t sn_usb_lost;
typedef struct {uint32_t order;uint8_t source,ch,p,mask,note[6];} sn_live;
static sn_live sn_held[SN_LIVE];
static uint32_t sn_order;
static uint8_t sn_ready,sn_flash_known,sn_format_armed,sn_dirty_draw=1,sn_battery=255;
static int sn_storage_rc=SS_IO,sn_error;
static uint32_t sn_ms,sn_draw_ms,sn_error_ms,sn_gen,sn_keys,sn_btn;
static uint32_t sn_down[NB],sn_long,sn_strip_hash[240/SN_STRIP];
static uint8_t sn_strip_valid[240/SN_STRIP];
static int sn_y,sn_oct,sn_last_beat=-1;
static const uint16_t sn_param[ST_PATCH_N]={P_E0,P_E1,P_E2,P_E3,P_E4,P_E5,P_E7,P_ATK,P_DEC,P_SUS,P_REL,
    P_LRATE,P_LD_PIT,P_LD_FLT,P_DIST,P_CHOR,P_DLY,P_REV};
static sm_track sn_mix[6];
static st_patch sn_patch[6];
static uint8_t sn_synced;
static int sn_range(uint32_t off,uint32_t n){return off<=SS_PHYS*SS_PAGE&&n<=SS_PHYS*SS_PAGE-off;}
static int sn_rd(void *ctx,uint32_t off,void *dst,uint32_t n){
    (void)ctx;if(!sn_flash_known||!sn_range(off,n))return -1;
    sn_flash_off=SN_BASE+off;sn_flash_stage=0x30;
    fm1_wdt_feed();sn_flash_stage=0x31;
    {int rc=st_read(SN_BASE+off,dst,n);sn_flash_stage=rc?0x3F:0;return rc;}
}
/* First FORMAT and boot-time delete recovery run before sn_ready.
 * At that point no transport can be started by the panel or MIDI. The
 * independent studio_write_unlock gate remains mandatory. */
static int sn_transport_busy(void){return sn_ready&&sa_running(&sn_app);}
static int sn_er(void *ctx,uint8_t p){
    (void)ctx;if(!sn_flash_known||!studio_write_unlock||p>=SS_PHYS||sn_transport_busy())return -1;
    sn_flash_off=SN_BASE+(uint32_t)p*SS_PAGE;sn_flash_stage=0x10;
    fm1_wdt_feed();sn_flash_stage=0x11;
    {int rc=st_erase(sn_flash_off);sn_flash_stage=rc?0x1F:0;return rc;}
}
static int sn_pr(void *ctx,uint32_t off,const void *src,uint32_t n){
    (void)ctx;if(!sn_flash_known||!studio_write_unlock||!n||n>256||
        (off&255u)+n>256||!sn_range(off,n)||sn_transport_busy())return -1;
    sn_flash_off=SN_BASE+off;sn_flash_stage=0x20;
    fm1_wdt_feed();sn_flash_stage=0x21;
    {int rc=st_prog(sn_flash_off,src,n);sn_flash_stage=rc?0x2F:0;return rc;}
}
static ss_io sn_io={0,sn_rd,sn_er,sn_pr};
static void sn_set_error(int rc){
    if(rc<0){sn_error=rc;sn_error_ms=fm1_ms;sn_dirty_draw=1;}
}
static void sn_send(uint8_t ch,uint8_t pitch,uint8_t vel){
    uint32_t st=(vel?0x90u:0x80u)|(ch-1u);
    midi_out_event((st>>4)|(st<<8)|((uint32_t)pitch<<16)|((uint32_t)vel<<24));
}
static void sn_queue(unsigned t,unsigned ch,unsigned p,unsigned v,unsigned send){
    uint16_t w=sn_w;
    if((uint16_t)(w-sn_r)>=SN_Q){sn_over=sn_panic=1;return;}
    sn_q[w%SN_Q]=(sn_event){(uint8_t)t,(uint8_t)ch,(uint8_t)p,(uint8_t)v,(uint8_t)send};
    RING_PUBLISH();sn_w=(uint16_t)(w+1u);
}
/* Motif playback owns a separate set of gate counts, so stopping a loop
 * never releases a note still held by a live input. Audio ISR alone
 * touches voice state. */
static void sn_ram_emit(void *ctx,unsigned p,unsigned v){
    unsigned t=sn_ram[sn_ram_active].track;(void)ctx;
    if(v){sn_ram_gate_track=(uint8_t)t;
        if(sn_ram_gate[p]<255&&sn_gate[t][p]<255){sn_ram_gate[p]++;sn_gate[t][p]++;trk_note_on(&trk[t],p,v);}
    }else if(sn_ram_gate[p]){
        sn_ram_gate[p]--;
        if(sn_gate[t][p]&&!--sn_gate[t][p])trk_note_off(&trk[t],p);
    }
}
static void sn_ram_drop(void){
    unsigned t=sn_ram_gate_track;
    for(unsigned p=0;p<128;p++)if(sn_ram_gate[p]){
        unsigned k=sn_ram_gate[p];sn_ram_gate[p]=0;
        if(sn_gate[t][p]){sn_gate[t][p]=sn_gate[t][p]>k?(uint8_t)(sn_gate[t][p]-k):0;
            if(!sn_gate[t][p])trk_note_off(&trk[t],p);}
    }
}
static void sn_ram_cancel(void){
    uint32_t f=irq_save();
    if(sn_ram_on){sn_ram_on=0;sn_ram_release=1;}
    sn_ram_pending=2;
    irq_restore(f);
}
static void sn_song_emit(void *ctx,unsigned t,unsigned ch,unsigned p,unsigned v){
    (void)ctx;(void)ch;
    if(v){if(sn_song_gate[t][p]<255&&sn_gate[t][p]<255){
        sn_song_gate[t][p]++;sn_gate[t][p]++;trk_note_on(&trk[t],p,v);}}
    else if(sn_song_gate[t][p]){
        sn_song_gate[t][p]--;
        if(sn_gate[t][p]&&!--sn_gate[t][p])trk_note_off(&trk[t],p);
    }
}
static void sn_song_drop(void){
    for(unsigned t=0;t<6;t++)for(unsigned p=0;p<128;p++)if(sn_song_gate[t][p]){
        unsigned k=sn_song_gate[t][p];sn_song_gate[t][p]=0;
        if(sn_gate[t][p]){
            sn_gate[t][p]=sn_gate[t][p]>k?(uint8_t)(sn_gate[t][p]-k):0;
            if(!sn_gate[t][p])trk_note_off(&trk[t],p);
        }
    }
}
static void sn_song_cancel(void){
    uint32_t f=irq_save();
    if(sn_song.state!=SQ_IDLE){sn_song.state=SQ_IDLE;sn_song_release=1;}
    sn_song.accept=0;irq_restore(f);
}
static int sn_song_begin(sp_player *p,ss_store *s,const sm_song *m,uint16_t first,uint16_t last,sp_ref_source refs,void *ctx){
    sn_song_cancel();sn_ram_cancel();sn_song.q=sn_transport_events.song;
    return sq_start(&sn_song,p,s,m,first,last,refs,ctx);
}
/* Audio ISR, one consumer; no main-loop storage or LCD calls. */
static void studio_audio_events(uint32_t n){
    unsigned t,p,ch;(void)n;
    if(sn_panic||panic_all_req){
        sn_r=sn_w;sn_panic=panic_all_req=0;
        for(t=0;t<6;t++){trk_all_off(&trk[t]);trk_fade_out(&trk[t]);}
        for(ch=0;ch<16;ch++)for(p=0;p<128;p++)if(sn_out[ch][p]){
            sn_out[ch][p]=0;sn_send((uint8_t)(ch+1),p,0);
        }
        memset(sn_gate,0,sizeof sn_gate);memset(sn_ram_gate,0,sizeof sn_ram_gate);
        sn_ram_on=sn_ram_release=0;sn_ram_pending=2;
        memset(sn_song_gate,0,sizeof sn_song_gate);sn_song_release=0;
        if(sn_song.state==SQ_RUN)sn_song.state=SQ_ERROR;
        sn_rec_on=0;
    }
    for(t=0;t<6;t++)engine_block(&trk[t]);
    if(sn_ram_release){sn_ram_release=0;sn_ram_drop();}
    if(sn_ram_on){
        sc_clock *c=&sn_ram[sn_ram_active],*old=c;
        if(sc_step_swap(&c,sn_ram_pending<2?&sn_ram[sn_ram_pending]:0,n,sn_ram_emit,0)){
            sn_ram_on=0;sn_ram_pending=2;sn_ram_drop();sn_over=1;
        }else if(c!=old){sn_ram_active=(uint8_t)(c==&sn_ram[1]);sn_ram_pending=2;}
        sn_ram_tick=c->tick;
    }
    if(sn_song_release){sn_song_release=0;sn_song_drop();}
    if(sn_rec_on){
        unsigned click=rc_step(&sn_rec_clock,n);
        if(click)click_req=(uint8_t)click;
        if(sn_rec_clock.done){
            if(sn_song.state==SQ_RUN){sn_song.state=SQ_IDLE;sn_song_drop();}
            sn_rec_on=0;
        }
    }
    if(sn_song.state==SQ_RUN&&sq_step(&sn_song,n,sn_song_emit,0))sn_song_drop();
    /* Bound work per block even after dense timestamp bursts. */
    for(unsigned k=0;k<48&&sn_r!=sn_w;k++){
        sn_event e=sn_q[sn_r%SN_Q];sn_r++;
        if(e.t>=6||!e.ch||e.ch>16||e.p>=128)continue;
        if(e.v){
            if(sn_gate[e.t][e.p]<255)sn_gate[e.t][e.p]++;
            trk_note_on(&trk[e.t],e.p,e.v);
        }else if(sn_gate[e.t][e.p]&&!--sn_gate[e.t][e.p])trk_note_off(&trk[e.t],e.p);
        if(e.send){
            uint8_t *x=&sn_out[e.ch-1][e.p];
            if(e.v){if(*x<255)(*x)++;sn_send(e.ch,e.p,e.v);}
            else if(*x&&!--*x)sn_send(e.ch,e.p,0);
        }
    }
}
static void sn_sync(void){
    unsigned t,p;int changed=0;
    sm_track mix[6];st_patch patch[6];
    if(!sn_ready)return;
    for(t=0;t<6;t++){
        mix[t]=sa_track(&sn_app,t);patch[t]=*sa_patch(&sn_app,t);
        if(!sn_synced||memcmp(&mix[t],&sn_mix[t],sizeof mix[t])||memcmp(&patch[t],&sn_patch[t],sizeof patch[t]))changed=1;
    }
    if(!changed)return;
    /* Tiny bounded publication while audio/core1 are parked. */
    {uint32_t f=irq_save();
        for(t=0;t<6;t++){
            track_t *q=&trk[t];
            q->p[P_LEVEL]=mix[t].volume;q->p[P_PAN]=(int16_t)mix[t].pan-64;q->p[P_MUTE]=mix[t].mute;
            q->p[P_VOICE]=V_POLY;q->p[P_AMODE]=q->p[P_MORPH]=q->p[P_FTYPE]=q->p[P_TRANS]=0;
            q->p[P_ED_FLT]=q->p[P_ED_PIT]=0;q->p[P_E6]=0;
            for(p=0;p<ST_PATCH_N;p++)q->p[sn_param[p]]=patch[t].v[p];
            q->eng_req=t==5?STUDIO_DRUM_ID:0;
        }
        trk_live=6;irq_restore(f);
    }
    memcpy(sn_mix,mix,sizeof mix);memcpy(sn_patch,patch,sizeof patch);sn_synced=1;
}
static void sn_sink(void *ctx,uint32_t tick,uint8_t t,uint8_t ch,uint8_t p,uint8_t v,uint16_t token){
    (void)ctx;(void)tick;(void)token;sn_sync();
    sn_queue(t,ch,p,v,0); /* outbound MIDI is opt-in in a later revision */
}
/* Portable controller remains responsible for navigation and edits.
 * Native RAM previews have their own audio sink and clock. */
static void sn_ram_ignore(void *ctx,uint32_t tick,uint8_t t,uint8_t ch,uint8_t p,uint8_t v,uint16_t token){
    (void)ctx;(void)tick;(void)t;(void)ch;(void)p;(void)v;(void)token;
}
static void sn_clock_reset(void){sn_ticks=fm1_ticks();sn_tick_rem=0;}
static void sn_ram_update(void){
    sp_player *p=&sn_app.player;uint32_t serial=sn_app.transport_serial;
    if(!p->running||!p->ram_mode){
        if(sn_ram_on)sn_ram_cancel();
        if(serial!=sn_ram_serial){sn_ram_serial=serial;sn_clock_reset();}
        return;
    }
    if(serial==sn_ram_serial&&sn_ram_on){
        if(sn_app.loop==1&&sn_ram_revision!=sn_app.motif_revision){
            unsigned slot;int rc;uint32_t f=irq_save();
            /* Revoke any unpublished edit before touching its buffer. */
            sn_ram_pending=2;slot=sn_ram_active^1u;irq_restore(f);
            rc=sc_prepare(&sn_ram[slot],sn_app.g.m.notes,sn_app.g.m.n,sn_app.g.m.bars,p->ram_track,p->song.t[p->ram_track],p->song.bpm);
            if(rc){sn_set_error(rc);return;}
            sn_ram_revision=sn_app.motif_revision;
            RING_PUBLISH();sn_ram_pending=(uint8_t)slot;
        }
        return;
    }
    if(serial==sn_ram_serial&&!sn_ram_on){sa_stop(&sn_app);return;}
    sn_ram_cancel();sn_ram_serial=serial;
    sn_ram_active=0;sn_ram_revision=sn_app.motif_revision;
    sn_ram[0].ev=sn_ram_events;sn_ram[1].ev=sn_transport_events.motif;
    {int rc=sc_prepare(&sn_ram[0],p->ram_notes,p->ram_count,p->end/SM_BAR,p->ram_track,p->song.t[p->ram_track],p->song.bpm);
     if(rc){sa_stop(&sn_app);sn_set_error(rc);return;}}
    sn_ram_tick=0;sn_clock_reset();RING_PUBLISH();sn_ram_on=1;
}
static void sn_record_cancel(void){
    uint32_t f=irq_save();sn_rec_on=0;click_req=0;irq_restore(f);
    if(sn_rec_back){sn_song_cancel();sp_stop(&sn_app.recorder.backing);}
    sn_rec_back=0;
}
static int sn_record_begin(void){
    sr_rec *r=&sn_app.recorder;int rc=SS_OK;
    sn_record_cancel();sn_ram_cancel();sn_song_cancel();
    rc_init(&sn_rec_clock,r->cfg.bpm,r->cfg.countin,r->cfg.bars,r->cfg.mode==SR_SINGLE);
    if(r->cfg.back_song){
        sm_song m=r->back_song;m.play_count=SM_PLAY_LOOP;m.t[r->cfg.track].mute=1;
        sn_song.q=sn_transport_events.song;
        rc=sq_start_delayed(&sn_song,&r->backing,r->s,&m,r->cfg.back_first,r->cfg.back_last,0,0,
                            (uint32_t)r->cfg.countin*SM_BAR,1);
        if(rc){sr_stop(r);ru_review_default(&sn_app.ru);return rc;}
        sn_rec_back=1;
    }
    /* Start both clocks at the same audio block, after all flash reads. */
    {uint32_t f=irq_save();if(sn_rec_back)sn_song.state=SQ_RUN;
     RING_PUBLISH();sn_rec_on=1;irq_restore(f);}
    return SS_OK;
}
static void sn_clock_service(void){
    uint32_t now=fm1_ticks(),delta=now-sn_ticks,us=delta/24u;
    sn_ticks=now;sn_tick_rem+=delta%24u;us+=sn_tick_rem/24u;sn_tick_rem%=24u;
    if(!sn_ready)return;
    if(ru_active(&sn_app.ru)){
        int rc=SS_OK;
        if(sn_rec_back&&sn_song.state==SQ_RUN)rc=sq_fill(&sn_song);
        if(rc||sn_song.state==SQ_ERROR||(!sn_rec_on&&!sn_rec_clock.done)){sn_song_faults++;sr_stop(&sn_app.recorder);
            if(sn_app.recorder.state==SR_REVIEW)ru_review_default(&sn_app.ru);
            sn_record_cancel();sn_set_error(SN_TIMING_ERROR);return;}
        if(!sn_rec_clock.started)return;
        rc=sr_advance(&sn_app.recorder,sn_rec_clock.tick);
        if(rc||!ru_active(&sn_app.ru)){
            sn_record_cancel();if(sn_app.recorder.state==SR_REVIEW)ru_review_default(&sn_app.ru);
            sn_set_error(rc);sn_dirty_draw=1;
        }
        return;
    }
    if(sn_app.g.type==SO_SONG&&sn_app.g.song.playing){
        int rc=SS_OK;
        if(sn_song.state==SQ_RUN)rc=sq_fill(&sn_song);
        sn_app.song_display_tick=sn_song.display;sn_app.song_display_pass=sn_song.pass;
        if(rc||sn_song.state==SQ_ERROR){sn_song_faults++;sa_stop(&sn_app);sn_set_error(rc?rc:SN_TIMING_ERROR);sn_dirty_draw=1;}
        else if(sn_song.state==SQ_DONE){sa_stop(&sn_app);sn_dirty_draw=1;}
        return;
    }
    if(sn_app.player.running&&sn_app.player.ram_mode){
        sn_app.player.tick=sn_ram_tick;
        if(sn_app.loop==1)sn_app.motif_pending=sn_ram_pending<2;
        return;
    }
    if(us&&sa_running(&sn_app)){
        int was=sa_running(&sn_app);
        while(us&&sa_running(&sn_app)){uint32_t k=us>1000000u?1000000u:us;
            int rc=sa_elapsed(&sn_app,k);if(rc){sn_set_error(rc);break;}us-=k;}
        if(was&&!sa_running(&sn_app))sn_dirty_draw=1;
    }
}
static unsigned sn_track(void){return sa_selected_track(&sn_app);}
static void sn_release(sn_live *h){
    unsigned t;
    if(!h->mask)return;
    for(t=0;t<6;t++)if(h->mask&(1u<<t))sn_queue(t,h->ch,h->note[t],0,0);
    h->mask=0;
}
static void sn_release_source(unsigned source){
    unsigned i;
    for(i=0;i<SN_LIVE;i++)if(sn_held[i].mask&&sn_held[i].source==source)sn_release(&sn_held[i]);
    if(ru_active(&sn_app.ru))sn_set_error(sr_release_source(&sn_app.recorder,sn_app.recorder.tick,(uint16_t)source));
}
static void sn_input(unsigned source,unsigned ch,unsigned pitch,unsigned vel){
    unsigned i,t,slot=SN_LIVE,mask=0;uint32_t age=0;
    if(!sn_ready||!source||!ch||ch>16||pitch>127||vel>127)return;
    if(ru_active(&sn_app.ru)&&sn_rec_clock.started)
        sn_set_error(ru_input(&sn_app.ru,sn_rec_clock.tick,(uint16_t)source,(uint8_t)ch,(uint8_t)pitch,(uint8_t)vel));
    if(!vel){
        for(i=0;i<SN_LIVE;i++){sn_live *h=&sn_held[i];uint32_t a=sn_order-h->order;
            if(h->mask&&h->source==source&&h->ch==ch&&h->p==pitch&&(slot==SN_LIVE||a>age)){slot=i;age=a;}}
        if(slot<SN_LIVE)sn_release(&sn_held[slot]);
        return;
    }
    for(i=0;i<SN_LIVE;i++)if(!sn_held[i].mask){slot=i;break;}
    if(slot==SN_LIVE){sn_over=sn_panic=1;return;}
    if(source==5||sn_app.page==SA_REC)mask=1u<<sn_track();
    else for(t=0;t<6;t++)if(sa_track(&sn_app,t).channel==ch)mask|=1u<<t;
    sn_held[slot]=(sn_live){++sn_order,(uint8_t)source,(uint8_t)ch,(uint8_t)pitch,0,{0}};
    sn_sync();
    for(t=0;t<6;t++)if(mask&(1u<<t)){
        sm_track m=sa_track(&sn_app,t);int p=(int)pitch+m.transpose;
        if(sn_app.page==SA_REC&&ru_active(&sn_app.ru)&&t==sn_track())p=(int)pitch+sn_app.recorder.cfg.transpose;
        if(p<0||p>127||m.mute)continue;
        sn_held[slot].mask|=(uint8_t)(1u<<t);sn_held[slot].note[t]=(uint8_t)p;
        sn_queue(t,ch,(unsigned)p,vel,0);
    }
}
static uint8_t sn_key_pitch[27];
static void sn_read_keys(void){
    uint32_t edge=fm1_input_note_edges(),now=fm1_in.notes,delta=now^sn_keys;unsigned k;
    /* Preserve a quick tap that completed between main-loop polls. */
    for(k=0;k<27;k++)if((edge&~now&~sn_keys)&(1u<<k)){
        int p=sn_track()==5?35+(int)k:53+(int)k+12*sn_oct;
        unsigned note=(unsigned)se_clamp(p,0,127);
        sn_input(5,1,note,100);sn_input(5,1,note,0);
    }
    for(k=0;k<27;k++)if(delta&(1u<<k)){
        if(now&(1u<<k)){
            int p=53+(int)k+12*sn_oct;
            if(sn_track()==5)p=35+(int)k;
            sn_key_pitch[k]=(uint8_t)se_clamp(p,0,127);
            sn_input(5,1,sn_key_pitch[k],100);
        }else sn_input(5,1,sn_key_pitch[k],0);
    }
    sn_keys=now;
}
static void sn_midi(void){
    unsigned limit=64;
    if(midi_in_overflow){
        mi_r=mi_w;midi_in_overflow=0;sn_over=sn_panic=1;return;
    }
    if(!usb.config){if(!sn_usb_lost){sn_release_source(1);sn_usb_lost=1;}}
    else sn_usb_lost=0;
    while(mi_r!=mi_w&&limit--){
        unsigned at=mi_r%MQ, pkt=midi_in_q[at],st=(pkt>>8)&255u,src=midi_in_source[at]?midi_in_source[at]:1;
        unsigned p=(pkt>>16)&127u,v=(pkt>>24)&127u,ch=(st&15u)+1;
        mi_r++;
        if(!pkt){sn_release_source(src);continue;}
        if((st&240u)==0x90u||(st&240u)==0x80u)sn_input(src,ch,p,(st&240u)==0x90u?v:0);
        else if((st&240u)==0xB0u&&(p==120||p==123))sn_release_source(src);
    }
}
static int sn_open(void){
    int rc=ss_open(&sn_store,sn_io);if(rc)return rc;
    studio_write_unlock=1;
    rc=sa_init(&sn_app,&sn_store,sn_sink,0);sn_app.ram_sink=sn_ram_ignore;
    sn_app.song_begin=sn_song_begin;sn_app.song_cancel=sn_song_cancel;
    sn_app.ru.external_backing=1;sn_app.version=FELUCCA_VERSION;
    if(rc){studio_write_unlock=0;return rc;}
    if((rc=so_index_build(&sn_store,sn_index,768))){studio_write_unlock=0;return rc;}
    sn_ready=1;sn_gen=sn_store.cur.gen;sn_synced=0;
    sn_sync();return SS_OK;
}
#if FELUCCA_OTA
static void studio_ota_boot(void){
    uint32_t f=irq_save(),id=FL_FAR(fl_jedec_ram)();irq_restore(f);
    flash_ok=id==0x856014u||id==0xB36014u;
    if(flash_ok){studio_ota_unlock=1;ota_boot_cleanup();studio_ota_unlock=0;}
}
static void studio_native_upgrade(void){
    if(!flash_ok)return;
    if(sn_ready&&(sg_dirty(&sn_app.g)||sa_locked(&sn_app)||sn_app.g.modal)){sn_set_error(SS_BUSY);return;}
    if(sn_ready){sa_stop(&sn_app);if(ru_active(&sn_app.ru))sr_cancel(&sn_app.recorder);}
    sn_panic=1;memset(sn_held,0,sizeof sn_held);
    /* Do not allow any data-region writes while the OTA handshake runs. */
    studio_write_unlock=0;studio_ota_unlock=1;
    ota_session();
    studio_ota_unlock=0;studio_write_unlock=sn_ready&&sn_store.ready;
    memset(sn_strip_valid,0,sizeof sn_strip_valid);sn_dirty_draw=1;
}
#endif
static void studio_native_boot(void){
    uint32_t f=irq_save(),id=FL_FAR(fl_jedec_ram)();irq_restore(f);
    sn_flash_known=id==0x856014u||id==0xB36014u;
    studio_write_unlock=0;
    sn_storage_rc=sn_flash_known?sn_open():SS_IO;
    sn_ms=fm1_ms;sn_clock_reset();sn_keys=fm1_in.notes;sn_btn=fm1_in.buttons;
    sn_dirty_draw=1;
}
static void sn_format(void){
    int rc;
    if(!sn_flash_known||sn_ready||sn_storage_rc!=SS_BAD)return;
    studio_write_unlock=1;sn_panic=1;
    rc=ss_format(&sn_store,sn_io);
    studio_write_unlock=0;
    if(!rc)rc=sn_open();
    sn_storage_rc=rc;sn_format_armed=0;sn_dirty_draw=1;
}
/* Main-loop physical button gestures; short fires on release, long once.
 * Both octave buttons together are reserved for inherited UBOOT recovery.
 */
static void sn_button(unsigned b,int hold){
    int rc=SS_OK;uint8_t key=0;
    if(!sn_ready){
        if(b==B_OCTDN)sn_format_armed=0;
        if(b==B_OCTUP&&!hold&&sn_storage_rc==SS_BAD)sn_format_armed=1;
        else if(b==B_OCTUP&&hold&&sn_format_armed)sn_format();
        sn_dirty_draw=1;return;
    }
    if(b==B_HOME&&hold){
        sa_stop(&sn_app);if(ru_active(&sn_app.ru))sr_stop(&sn_app.recorder);
        sn_record_cancel();sn_ram_cancel();memset(sn_held,0,sizeof sn_held);sn_panic=1;sn_dirty_draw=1;return;
    }
    if(b==B_OCTDN||b==B_OCTUP){
        if(!sn_app.g.modal&&(sn_app.page==SA_REC&&sn_app.recorder.state!=SR_REVIEW||
           sn_app.page==SA_INST||sn_app.page==SA_ROUTE||sn_app.page>=SA_OSC)){
            if(!hold)sn_oct=(int)se_clamp(sn_oct+(b==B_OCTUP?1:-1),-4,4);
            sn_dirty_draw=1;return;
        }
        key=b==B_OCTUP?SA_PLUS:SA_MINUS;
    }else switch(b){
    case B_EDIT:key=SA_EDIT;break;case B_SEQ:key=SA_SEQ;break;
    case B_REC:key=SA_REC_KEY;break;case B_SAVE:key=SA_SAVE_KEY;break;
    case B_GLO:key=SA_GLO;break;case B_PLAY:key=SA_PLAY;break;
    case B_HOME:key=SA_BACK;break;case B_SCL:key=SA_SEL;break;
    case B_ARP:key=SA_ROUTING;break;case B_ENV:key=SA_ENV_KEY;break;
    case B_LFO:key=SA_LFO_KEY;break;case B_FX:key=SA_FX_KEY;break;
    default:break;}
    if(key){int rec_was=ru_active(&sn_app.ru);sn_sync();rc=sa_key(&sn_app,key,hold);sn_sync();sn_ram_update();
        sn_app.ru.external_backing=1;
        if(!rec_was&&ru_active(&sn_app.ru)){sn_clock_reset();rc=sn_record_begin();}
        else if(rec_was&&!ru_active(&sn_app.ru))sn_record_cancel();
        sn_set_error(rc);}
    sn_dirty_draw=1;
}
static void studio_native_poll(void){
    uint32_t released,pressed=fm1_input_edges(&released);
    uint32_t now=fm1_ms,buttons=fm1_in.buttons,delta=buttons^sn_btn;
    unsigned b,k;static const uint8_t enc[NE]={SE_SELECT,SE_ALGORITHM,SE_PRESET,SE_K1,SE_K2,SE_K3,SE_K4};
    sn_clock_service();
    {uint8_t b=(uint8_t)batt_shown();if(b!=sn_battery){sn_battery=b;sn_dirty_draw=1;}}
    if(sn_ready&&sn_over){
        sn_over=0;sa_stop(&sn_app);sn_ram_cancel();if(ru_active(&sn_app.ru))sr_stop(&sn_app.recorder);sn_record_cancel();
        memset(sn_held,0,sizeof sn_held);sn_panic=1;sn_set_error(SS_FULL);
    }
    for(b=0;b<NB;b++){
        uint32_t bit=1u<<panel.btn[b],both=(1u<<panel.btn[B_OCTUP])|(1u<<panel.btn[B_OCTDN]);
        if((buttons&both)==both&&(b==B_OCTUP||b==B_OCTDN)){sn_long|=1u<<b;continue;}
        if((pressed&released&~buttons&~sn_btn)&bit){sn_button(b,0);continue;}
        if(delta&bit){
            if(buttons&bit){sn_down[b]=now;sn_long&=~(1u<<b);}
            else if(!(sn_long&(1u<<b)))sn_button(b,0);
        }else if((buttons&bit)&&!(sn_long&(1u<<b))&&now-sn_down[b]>=500u){
            sn_long|=1u<<b;sn_button(b,1);
        }
    }sn_btn=buttons;
    for(k=0;k<NE;k++){int32_t d=panel_enc(k);if(d&&sn_ready){sn_set_error(sa_knob(&sn_app,enc[k],d));sn_sync();sn_ram_update();sn_dirty_draw=1;}}
    if(!sn_ready){mi_r=mi_w;sn_keys=fm1_in.notes;fm1_input_note_edges();return;}
    if(!sn_store.ready){studio_write_unlock=0;sn_ready=0;sn_panic=1;sn_storage_rc=SS_IO;sn_dirty_draw=1;return;}
    if(sn_store.ready&&sn_store.cur.gen!=sn_gen){
        sn_gen=sn_store.cur.gen;
        if(!sa_running(&sn_app))sn_set_error(so_index_build(&sn_store,sn_index,768));
    }
    sn_read_keys();sn_midi();sn_app.keyboard_oct=(int8_t)sn_oct;
    {unsigned t,i,n=0;
     if(sn_diag_serial!=sn_app.transport_serial){sn_diag_serial=sn_app.transport_serial;sn_diag_kills=voice_kills;sn_diag_late=felucca_dbg.late;}
     for(t=0;t<6;t++){unsigned v=0;for(i=0;i<NVOICE;i++)v+=trk[t].v[i].active&&trk[t].v[i].stage!=4u;
         sn_app.monitor_voices[t]=(uint8_t)v;n+=v;}
     sn_app.monitor_cpu=(uint16_t)((song.cpu_q8*100u+128u)/256u);
     sn_app.monitor_cores=fm1_mc_on?2:1;sn_app.monitor_steals=voice_kills-sn_diag_kills;
     sn_app.monitor_late=felucca_dbg.late-sn_diag_late;sn_app.monitor_faults=sn_song_faults;
     sn_app.monitor_queued=sn_song.state==SQ_RUN?(uint16_t)sq_used(&sn_song):0;
     sn_app.ru.voices=(uint16_t)n;sn_app.ru.cpu=sn_app.monitor_cpu;sn_app.ru.steals=sn_app.monitor_steals;}
    if(sn_error&&now-sn_error_ms>1800u){sn_error=0;sn_dirty_draw=1;}
}
/* Render in strips with CRC of final pixels, no full-screen clear over
 * live content. AF_X font data uses packed one-bit glyphs. */
static void sn_rect(void *ctx,int x,int y,int w,int h,uint16_t col){
    int i,j;(void)ctx;
    if(y<sn_y){h-=sn_y-y;y=sn_y;}
    if(y+h>sn_y+SN_STRIP)h=sn_y+SN_STRIP-y;
    if(x<0){w+=x;x=0;}if(x+w>240)w=240-x;
    if(w<=0||h<=0)return;
    col=swap16(col);
    for(j=y;j<y+h;j++)for(i=x;i<x+w;i++)cv_px[(j-sn_y)*240+i]=col;
}
static void sn_text(void *ctx,int x,int y,const char *s,uint16_t col){
    (void)ctx;if(y+8<sn_y||y>=sn_y+SN_STRIP)return;
    for(;*s&&x<240;s++,x+=6){
        aag_t g=ag(&AF_X,glyph(&AF_X,(uint8_t)*s));unsigned i,j,k=0;
        for(j=0;j<g.bh;j++)for(i=0;i<g.bw;i++,k++)
            if((AF_X.data[g.off+(k>>3)]>>(7u-(k&7u)))&1u)
                sn_rect(0,x+g.bx+(int)i,y+g.by+(int)j,1,1,col);
    }
}
static se_canvas sn_canvas={0,sn_rect,sn_text};
static void sn_draw_status(void){
    const se_canvas *c=&sn_canvas;
    sd_rect(c,0,0,240,240,SD_BG);sd_text(c,6,8,"MASHINA STUDIO",SD_ACC);
    sd_text(c,6,22,FELUCCA_VERSION,SD_ACC);
    if(sn_storage_rc==SS_BAD){
        sd_text(c,6,36,"NO VALID STUDIO DATA",SD_TEXT);
        sd_text(c,6,64,"BACK UP OLD FIRMWARE FIRST",SD_WHITE);
        sd_text(c,6,82,"FORMAT REUSES OLD DATA AREA",SD_TEXT);
        sd_text(c,6,118,sn_format_armed?"HOLD OCT+ TO FORMAT":"OCT+ ARM FORMAT",SD_ACC);
        sd_text(c,6,140,"OCT- CANCEL",SD_TEXT);
    }else{
        sd_text(c,6,48,"STORAGE READ ERROR",SD_WHITE);
        sd_text(c,6,80,"NO FORMAT OR WRITE ALLOWED",SD_TEXT);
    }
    sd_text(c,6,208,"HOLD BOTH OCT TO UBOOT",SD_DIM);
}
/* Physical navigation LEDs: inherited measured mapping and PWM levels. */
static void studio_native_leds(void){
    static uint8_t init;
    uint8_t on[FM1_NCOL]={0},dim[FM1_NCOL]={0};
    unsigned active=NB;uint32_t held=fm1_in.buttons;
    if(fm1_led_anim_on())return;
    if(!init){led_pos_init();init=1;}
    if(sn_ready){
        switch(sn_app.page){
        case SA_MOTIF:case SA_LIBRARY_M:active=B_EDIT;break;
        case SA_SONG:case SA_LIBRARY_S:active=B_SEQ;break;
        case SA_REC:active=B_REC;break;
        case SA_SAVE:active=B_SAVE;break;
        case SA_STORAGE:case SA_MIX:case SA_MONITOR:case SA_SYSTEM:active=B_GLO;break;
        case SA_HOME:active=B_HOME;break;
        case SA_INST:case SA_OSC:case SA_FILTER:active=B_SCL;break;
        case SA_ROUTE:active=B_ARP;break;
        case SA_ENV:active=B_ENV;break;
        case SA_LFO:active=B_LFO;break;
        case SA_FX:active=B_FX;break;
        }
        if(sn_app.g.modal)active=B_SAVE;
        if(sn_app.ru.armed||ru_active(&sn_app.ru)||sn_app.recorder.state==SR_REVIEW)led_put(on,panel.btn[B_REC],1);
        if(sa_running(&sn_app))on[LED_PLAY_GREEN>>3]|=(uint8_t)(1u<<(LED_PLAY_GREEN&7u));
    }else if(sn_storage_rc==SS_BAD){active=B_OCTUP;}
    for(unsigned k=0;k<NB;k++){
        unsigned id=panel.btn[k];
        if(k==active||(held&(1u<<id)))led_put(on,id,1);
        else led_put(dim,id,1);
    }
    for(unsigned k=0;k<27;k++)if(fm1_in.notes&(1u<<k))led_put(on,14u+k,1);
    fm1_led_dim_level(0);
    for(unsigned k=0;k<FM1_NCOL;k++){
        fm1_led_breath[k]=fm1_led_hi[k]=0;fm1_led_dim[k]=dim[k];
        fm1_led_mid[k]=(uint8_t)(dim[k]&~on[k]);fm1_led[k]=on[k];
    }
}
static void studio_native_draw(void){
    unsigned s;uint32_t now=fm1_ms,motif_tick=SP_INF,song_tick=SP_INF,song_pass=1;uint8_t motif_pending=0;
    if(!sn_dirty_draw&&!ui.uboot){
        int live=sn_ready&&(sa_running(&sn_app)||sn_app.page==SA_HOME||sn_app.page==SA_MONITOR||sn_app.page==SA_SYSTEM||sn_app.page==SA_REC);
        if(!live||now-sn_draw_ms<100u)return;
    }
    sn_draw_ms=now;sn_dirty_draw=0;
    /* Freeze the piano-roll playhead for the entire LCD frame, even
     * while clock service advances between successive 16-row strips. */
    if(sn_ready&&sn_app.page==SA_MOTIF&&sn_app.loop==1&&sn_app.player.running){motif_tick=sn_app.player.tick;motif_pending=sn_app.motif_pending;}
    if(sn_ready&&sn_app.page==SA_SONG&&sn_app.g.song.playing){song_tick=sn_app.song_display_tick;song_pass=sn_app.song_display_pass;}
    for(s=0;s<240/SN_STRIP;s++){
        uint32_t crc;
        sn_y=(int)(s*SN_STRIP);lcd_sync();sn_clock_service();
        /* Bound input polling latency even during a full LCD redraw. */
        if(sn_ready&&ru_active(&sn_app.ru)){sn_read_keys();sn_midi();}
        if(sn_ready){
            if(sn_app.page==SA_MOTIF&&!sn_app.g.modal)sd_motif_view(&sn_canvas,&sn_app.g.m,motif_tick,sn_app.monitor,motif_pending);
            else if(sn_app.page==SA_SONG&&!sn_app.g.modal)sd_song_view(&sn_canvas,&sn_app.g.song,song_tick,song_pass);
            else sa_draw(&sn_app,&sn_canvas);
        }else sn_draw_status();
        sd_battery(&sn_canvas,sn_battery);
        if(sn_error&&!(sn_ready&&sn_app.g.modal&&sn_error==SS_BUSY)){
            sd_rect(&sn_canvas,0,218,240,22,SD_BG);
            sd_text(&sn_canvas,4,224,sn_error==SS_FULL?"FULL / BUFFER LIMIT":sn_error==SS_BUSY?"BLOCKED / CONFIRM":sn_error==SS_MISSING?"NOT FOUND":sn_error==SS_BAD?"INVALID / OVERLAP":sn_error==SN_TIMING_ERROR?"SONG TIMING ERROR":"STORAGE ERROR",SD_WHITE);
        }
        if(ui.uboot){sd_rect(&sn_canvas,0,0,240,16,SD_BG);sd_label(&sn_canvas,4,4,"UBOOT IN ",ui.uboot,SD_WHITE);}
        crc=2166136261u;for(unsigned i=0;i<240u*SN_STRIP;i++)crc=(crc^cv_px[i])*16777619u;
        if(!sn_strip_valid[s]||sn_strip_hash[s]!=crc){
            lcd_blit(0,s*SN_STRIP,240,SN_STRIP,cv_px);sn_strip_hash[s]=crc;sn_strip_valid[s]=1;
        }
        fm1_wdt_feed();
    }
}
