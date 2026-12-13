/* REC page and take-review controller. Does not own input adapters or
 * audio sink; caller supplies buffers, transport events and diagnostics.
 * Backing last bar is exclusive internally, inclusive 1-based on screen.
 */
#ifndef STUDIO_REC_UI_H
#define STUDIO_REC_UI_H
#include "manage.h"
enum {RU_NONE,RU_PREVIEW,RU_STOP_PREVIEW};
enum {RU_ACCEPT,RU_RETRY,RU_CANCEL};
typedef struct {
    ss_store *s;sr_rec *r;sr_config cfg;
    sm_note *a,*b;uint16_t cap,back_bars,back_bpm;uint32_t gen;
    sp_sink sink;void *ctx;
    char name[17],back_name[17];
    uint8_t armed,page,back_on,preview,choice,empty_confirm,external_backing;
    uint16_t voices,cpu;uint32_t steals;
} ru_ui;
/* Native storage initialization precedes ru_init(). A zero-initialized
 * controller has no recorder binding and is not recording. */
static int ru_active(const ru_ui *u){return u&&u->r&&(u->r->state==SR_RECORD||u->r->state==SR_COUNTIN);}
static int ru_locked(const ru_ui *u){return u&&(ru_active(u)||(u->r&&u->r->state==SR_REVIEW)||u->preview);}
static void ru_init(ru_ui *u,ss_store *s,sr_rec *r,sm_note *a,sm_note *b,uint16_t cap,sp_sink sink,void *ctx){
    memset(u,0,sizeof *u);u->s=s;u->r=r;u->a=a;u->b=b;u->cap=cap;u->sink=sink;u->ctx=ctx;
    u->gen=s->cur.gen;u->cfg.bars=1;u->cfg.bpm=120;u->cfg.channel=1;u->cfg.mode=SR_OVERDUB;
}
static int ru_motif(ru_ui *u,uint16_t id){
    sm_motif m;int rc;char name[17]={0};
    if(ru_locked(u)||!se_fresh(u->s,u->gen))return SS_BUSY;
    if((rc=sm_mopen(u->s,id,&m))||(rc=ss_read(u->s,m.rec.off+SO_HEAD,name,16)))return rc;
    u->cfg.motif=id;u->cfg.bars=m.bars;sg_name_copy(u->name,name);return SS_OK;
}
static int ru_back(ru_ui *u,uint16_t id){
    sm_song song;uint16_t bars;int rc;char name[17]={0};
    if(ru_locked(u)||!se_fresh(u->s,u->gen))return SS_BUSY;
    if((rc=sm_sopen(u->s,id,&song))||(rc=sm_validate_song(u->s,&song,&bars)))return rc;
    if(!bars)return SS_MISSING;
    if((rc=ss_read(u->s,song.rec.off+SO_HEAD,name,16)))return rc;
    u->cfg.back_song=id;u->cfg.back_first=0;u->cfg.back_last=bars;u->back_bars=bars;u->back_bpm=song.bpm;
    sg_name_copy(u->back_name,name);return SS_OK;
}
static int ru_from_song(ru_ui *u,const se_song *e,uint16_t motif){
    int rc;uint32_t end;
    if(e->dirty||e->playing||e->audition||!se_fresh(e->s,e->gen)||e->s!=u->s)return SS_BUSY;
    if(e->bar>=e->length)return SS_BAD;
    if((rc=ru_motif(u,motif))||(rc=ru_back(u,e->id)))return rc;
    u->cfg.track=e->track;u->cfg.back_first=e->bar;end=(uint32_t)e->bar+u->cfg.bars;
    u->cfg.back_last=(uint16_t)(end>u->back_bars?u->back_bars:end);
    u->back_on=1;u->page=1;return SS_OK;
}
static int ru_knob(ru_ui *u,uint8_t k,int32_t steps){
    static const uint16_t grids[]={0,480,320,240,160,120,80,60,40};
    uint16_t id;unsigned i;int rc;
    if(k==SE_SELECT){
        if(u->r->state==SR_REVIEW)return SS_BUSY;
        u->page=(uint8_t)se_clamp((int32_t)u->page+se_clamp(steps,-1,1),0,1);return SS_OK;
    }
    if(ru_locked(u)||!se_fresh(u->s,u->gen))return SS_BUSY;
    steps=se_clamp(steps,-65535,65535);if(!steps)return SS_OK;
    if(k==SE_PRESET){if((rc=se_browse(u->s,SO_MOTIF,u->cfg.motif,steps,&id)))return rc;return ru_motif(u,id);}
    if(k==SE_ALGORITHM){u->cfg.track=(uint8_t)se_clamp(u->cfg.track+steps,0,5);u->cfg.channel=u->cfg.track==5?10:u->cfg.track+1;u->cfg.transpose=0;return SS_OK;}
    if(!u->page){
        if(k==SE_K1)u->cfg.bars=(uint8_t)se_clamp(u->cfg.bars+steps,1,32);
        else if(k==SE_K2){for(i=0;i<9&&grids[i]!=u->cfg.grid;i++);u->cfg.grid=grids[se_clamp((int32_t)i+steps,0,8)];}
        else if(k==SE_K3)u->cfg.countin=(uint8_t)se_clamp(u->cfg.countin+steps,0,4);
        else if(k==SE_K4)u->cfg.mode=(uint8_t)se_clamp(u->cfg.mode+steps,0,2);
        else return SS_BAD;
    }else{
        if(k==SE_K1){if((rc=se_browse(u->s,SO_SONG,u->cfg.back_song,steps,&id)))return rc;return ru_back(u,id);}
        if(!u->cfg.back_song||!u->back_bars)return SS_MISSING;
        if(k==SE_K2)u->cfg.back_first=(uint16_t)se_clamp(u->cfg.back_first+steps,0,u->cfg.back_last-1);
        else if(k==SE_K3)u->cfg.back_last=(uint16_t)se_clamp(u->cfg.back_last+steps,u->cfg.back_first+1,u->back_bars);
        else if(k==SE_K4)u->back_on=(uint8_t)se_clamp(u->back_on+steps,0,1);
        else return SS_BAD;
    }return SS_OK;
}
static int ru_page(ru_ui *u,uint8_t page){
    if(page>1)return SS_BAD;
    u->page=page;return SS_OK;
}
static int ru_arm(ru_ui *u){
    if(ru_locked(u)||!u->cfg.motif)return SS_BUSY;
    u->armed^=1;return SS_OK;
}
static int ru_start(ru_ui *u){
    sr_config cfg=u->cfg;int rc;
    if(!se_fresh(u->s,u->gen))return SS_BUSY;
    if(!u->back_on)cfg.back_song=0;
    cfg.external_backing=u->external_backing;
    rc=sr_start(u->r,u->s,&cfg,u->a,u->b,u->cap,u->sink,u->ctx);
    if(!rc){u->armed=0;u->voices=u->cpu=0;u->steals=0;u->empty_confirm=0;}
    return rc;
}
static void ru_review_default(ru_ui *u){
    u->choice=(u->r->cfg.mode==SR_REPLACE&&u->r->has_last&&u->r->n==0)?SR_LAST:SR_CURRENT;
    u->empty_confirm=0;
}
static int ru_play(ru_ui *u){
    int rc;
    if(ru_active(u)){sr_stop(u->r);if(u->r->state==SR_REVIEW)ru_review_default(u);return SS_OK;}
    if(u->r->state==SR_REVIEW)return SS_BUSY;
    if(u->preview){u->preview=0;return RU_STOP_PREVIEW;}
    if(!u->cfg.motif)return SS_MISSING;
    if(!u->armed){u->preview=1;return RU_PREVIEW;}
    rc=ru_start(u);return rc;
}
static int ru_elapsed(ru_ui *u,uint32_t us){
    int active=ru_active(u),rc=sr_elapsed(u->r,us);
    if(active&&u->r->state==SR_REVIEW)ru_review_default(u);
    return rc;
}
static int ru_input(ru_ui *u,uint32_t tick,uint16_t source,uint8_t ch,uint8_t p,uint8_t v){
    int active=ru_active(u),rc;
    if(!active)return SS_OK;
    rc=sr_input(u->r,tick,source,ch,p,v);
    if(u->r->state==SR_REVIEW)ru_review_default(u);
    return rc;
}
static int ru_select_take(ru_ui *u,uint8_t which){
    const sm_note *n;uint16_t count;int rc=sr_take(u->r,which,&n,&count);
    if(!rc){u->choice=which;u->empty_confirm=0;}return rc;
}
/* ACCEPT transfers selected take into volatile MOTIF editor; does not
 * write flash. Caller must resolve dirty editor before starting REC.
 * Retry discards review only after explicit user choice. */
static int ru_review(ru_ui *u,uint8_t op,int confirm,se_motif *e,sm_note *buf,uint16_t cap){
    const sm_note *n;uint16_t count;int rc;
    if(u->r->state!=SR_REVIEW)return SS_BAD;
    if(op==RU_CANCEL){sr_cancel(u->r);return SS_OK;}
    if(op==RU_RETRY){if(!confirm)return SS_BUSY;sr_cancel(u->r);return ru_start(u);}
    if(op!=RU_ACCEPT||!e||!buf||e->dirty||!se_fresh(u->s,u->gen))return SS_BUSY;
    if((rc=sr_take(u->r,u->choice,&n,&count)))return rc;
    if(!count&&u->r->cfg.mode==SR_REPLACE&&!confirm){u->empty_confirm=1;return SS_BUSY;}
    if(count>cap)return SS_FULL;
    if(buf!=n){unsigned i;for(i=0;i<count;i++)buf[i]=n[i];}
    memset(e,0,sizeof *e);e->s=u->s;e->notes=buf;e->id=u->cfg.motif;e->cap=cap;
    e->gen=u->gen;e->n=count;e->bars=u->cfg.bars;e->grid=e->dur=120;e->vel=100;e->pitch=60;e->low=48;e->dirty=1;
    sg_name_copy(e->name,u->name);se_mview(e);
    sr_cancel(u->r);u->empty_confirm=0;return SS_OK;
}
#endif
