/* Browser bridge: same portable C application, simulated NOR in WASM.
 * Audio, canvas, keyboard and browser persistence are supplied by JS.
 * Not a device image; cannot access physical flash or USB firmware update.
 */
#define STUDIO_FREESTANDING 1
#include "app.h"
void *memset(void *d,int v,unsigned n){unsigned char *p=d;while(n--)*p++=(unsigned char)v;return d;}
void *memcpy(void *d,const void *s,unsigned n){unsigned char *p=d;const unsigned char *q=s;while(n--)*p++=*q++;return d;}
int memcmp(const void *a,const void *b,unsigned n){const unsigned char *p=a,*q=b;while(n--){if(*p!=*q)return *p-*q;p++;q++;}return 0;}
__attribute__((import_module("env"),import_name("rect"))) void host_rect(int,int,int,int,int);
__attribute__((import_module("env"),import_name("text"))) void host_text(int,int,const char *,int);
__attribute__((import_module("env"),import_name("note"))) void host_note(int,int,int,int,int,int);
static uint8_t media[SS_PHYS*SS_PAGE];
static ss_store store;
static sa_app app;
static int ready;
static int rd(void *ctx,uint32_t off,void *dst,uint32_t n){
    (void)ctx;if(off>sizeof media||n>sizeof media-off)return -1;memcpy(dst,media+off,n);return 0;
}
static int er(void *ctx,uint8_t p){(void)ctx;if(p>=SS_PHYS)return -1;memset(media+p*SS_PAGE,255,SS_PAGE);return 0;}
static int pr(void *ctx,uint32_t off,const void *src,uint32_t n){
    const uint8_t *p=src;unsigned i;(void)ctx;
    if(off>sizeof media||n>sizeof media-off||n>256||(off&255u)+n>256)return -1;
    for(i=0;i<n;i++)if((media[off+i]&p[i])!=p[i])return -1;
    for(i=0;i<n;i++)media[off+i]&=p[i];return 0;
}
static void draw_rect(void *ctx,int x,int y,int w,int h,uint16_t c){(void)ctx;host_rect(x,y,w,h,c);}
static void draw_text(void *ctx,int x,int y,const char *s,uint16_t c){(void)ctx;host_text(x,y,s,c);}
static void sink(void *ctx,uint32_t tick,uint8_t t,uint8_t ch,uint8_t p,uint8_t v,uint16_t tok){
    (void)ctx;host_note((int)tick,t,ch,p,v,tok);
}
static se_canvas canvas={0,draw_rect,draw_text};
static int seed(void){
    static const sm_note bass[]={{0,240,36,110},{480,180,36,100},{720,120,43,100},{960,240,39,110},{1440,240,34,98}};
    static const sm_note chord[]={{0,720,60,84},{0,720,63,80},{0,720,67,82},{960,720,58,84},{960,720,62,80},{960,720,65,82}};
    static const sm_note drums[]={{0,100,36,120},{0,60,42,84},{240,60,42,70},{480,100,38,110},{480,60,42,90},{720,60,42,72},{960,100,36,120},{960,60,42,85},{1200,60,42,73},{1440,100,38,110},{1440,60,42,90},{1680,60,46,75}};
    uint8_t b[256];unsigned t,i,pos=SM_SHEAD;int rc;
    if((rc=sm_save_motif(&store,1,"BASS",1,bass,sizeof bass/sizeof *bass,b,sizeof b))||
       (rc=sm_save_motif(&store,2,"CHORDS",1,chord,sizeof chord/sizeof *chord,b,sizeof b))||
       (rc=sm_save_motif(&store,3,"DRUMS",1,drums,sizeof drums/sizeof *drums,b,sizeof b))||
       (rc=sm_save_motif(&store,4,"EMPTY",1,0,0,b,sizeof b)))return rc;
    memset(b,0,sizeof b);memcpy(b,"STARTER",7);ss_p16(b+16,120);
    for(t=0;t<6;t++){
        uint8_t *p=b+20+t*8;unsigned id=t==0?1:t==1?2:t==5?3:0;
        p[2]=(uint8_t)(t==5?10:t+1);p[5]=(uint8_t)(t==5?0:t==1?3:t);p[6]=100;p[7]=64;
        if(id){ss_p16(p,4);for(i=0;i<4;i++){ss_p16(b+pos,(uint16_t)i);ss_p16(b+pos+2,(uint16_t)id);pos+=4;}}
    }
    return sm_save_song(&store,1,b,pos);
}
uint32_t studio_media(void){return (uint32_t)(uintptr_t)media;}
uint32_t studio_media_size(void){return sizeof media;}
int studio_boot(int fresh){
    ss_io io={0,rd,er,pr};int rc;
    ready=0;
    if(fresh){
        memset(media,255,sizeof media);
        if((rc=ss_format(&store,io))||(rc=seed()))return rc;
    }else if((rc=ss_open(&store,io)))return rc;
    rc=sa_init(&app,&store,sink,0);ready=!rc;return rc;
}
int studio_key(int k,int hold){return ready?sa_key(&app,(uint8_t)k,hold):SS_IO;}
int studio_knob(int k,int delta){return ready?sa_knob(&app,(uint8_t)k,delta):SS_IO;}
int studio_elapsed(int us){return ready&&us>=0?sa_elapsed(&app,(uint32_t)us):SS_BAD;}
int studio_input(int src,int ch,int p,int v){
    if(!ready||src<0||src>65535||ch<1||ch>16||p<0||p>127||v<0||v>127)return SS_BAD;
    return sa_input(&app,(uint16_t)src,(uint8_t)ch,(uint8_t)p,(uint8_t)v);
}
int studio_monitor(int track){
    if(!ready||track<0||track>5||sa_locked(&app))return SS_BUSY;
    app.monitor=(uint8_t)track;return SS_OK;
}
int studio_live_track(void){return app.page==SA_REC?app.ru.cfg.track:app.g.type==SO_SONG?app.g.song.track:app.monitor;}
int studio_live_pitch(int p){int t=studio_live_track(),tr=0;
    if(app.page==SA_REC)tr=ru_active(&app.ru)?app.recorder.cfg.transpose:app.ru.cfg.transpose;
    else tr=sa_track(&app,(unsigned)t).transpose;
    p+=tr;return p<0||p>127?-1:p;
}
int studio_track_preset(int t){return t>=0&&t<6?sa_track(&app,(unsigned)t).preset:0;}
int studio_track_mute(int t){return t>=0&&t<6?sa_track(&app,(unsigned)t).mute:0;}
int studio_track_volume(int t){return t>=0&&t<6?sa_track(&app,(unsigned)t).volume:100;}
int studio_track_pan(int t){return t>=0&&t<6?sa_track(&app,(unsigned)t).pan:64;}
int studio_page(void){return app.page;}
int studio_modal(void){return app.g.modal;}
int studio_dirty(void){return sg_dirty(&app.g);}
int studio_generation(void){return (int)store.cur.gen;}
int studio_running(void){return sa_running(&app);}
int studio_record_state(void){return app.recorder.state;}
int studio_id(void){return sg_id(&app.g);}
int studio_notes(void){return app.g.type==SO_MOTIF?app.g.m.n:0;}
int studio_song_length(void){return app.g.type==SO_SONG?app.g.song.length:0;}
int studio_take_count(void){return app.ru.choice==SR_LAST?app.recorder.last_n:app.recorder.n;}
int studio_beat(void){
    if(app.recorder.state==SR_COUNTIN)return (int)(app.recorder.tick/480u);
    if(app.recorder.state==SR_RECORD)return (int)((app.recorder.tick-app.recorder.origin)/480u+(uint32_t)app.recorder.cfg.countin*4u);
    return -1;
}
void studio_diagnostics(int voices,int steals){
    app.ru.voices=(uint16_t)(voices<0?0:voices);app.ru.steals=(uint32_t)(steals<0?0:steals);
}
void studio_draw(void){if(ready)sa_draw(&app,&canvas);}
