/* Portable MOTIF and SONG edit sessions; buffers owned by caller.
 * Mutations are volatile until explicit save. UI/controller must serialize
 * storage and transport; no writes from display or knob events.
 */
#ifndef STUDIO_EDIT_H
#define STUDIO_EDIT_H
#include "record.h"
#define SE_COLS 16u
#define SE_ROWS 16u
#define SE_BARS 8u
#define SE_NO 65535u
typedef struct {
    ss_store *s;sm_note *notes;
    uint16_t id,n,cap,tick,view,grid,dur,selected;
    uint32_t gen;
    int16_t offset;
    uint8_t pitch,low,vel,bars,dirty;
    char name[17];
} se_motif;
typedef struct {uint16_t bar,id;uint8_t bars,track;} se_occ;
typedef struct {
    ss_store *s;se_occ *occ;
    uint16_t id,n,cap,bar,view,start,pending,length;
    uint32_t gen;
    uint8_t track,pending_bars,dirty,audition,playing,play_count;
    sm_track t[6];st_patch patch[6];uint16_t bpm;char name[17],pending_name[17];
} se_song;
static int32_t se_clamp(int32_t n,int32_t lo,int32_t hi){return n<lo?lo:n>hi?hi:n;}
static int se_fresh(ss_store *s,uint32_t gen){return s&&s->ready&&s->cur.gen==gen;}
static int se_note_hit(const se_motif *e,uint16_t i){
    sm_note n=e->notes[i];
    return n.pitch==e->pitch&&n.start<(uint32_t)e->tick+e->grid&&
           (uint32_t)n.start+n.dur>e->tick;
}
static void se_pick(se_motif *e){
    unsigned i;e->selected=SE_NO;
    /* Prefer attacks in the cursor cell over sustaining notes. */
    for(i=0;i<e->n;i++)if(se_note_hit(e,(uint16_t)i)&&e->notes[i].start>=e->tick){e->selected=(uint16_t)i;return;}
    for(i=0;i<e->n;i++)if(se_note_hit(e,(uint16_t)i)){e->selected=(uint16_t)i;return;}
}
static void se_mview(se_motif *e){
    uint32_t span=e->grid*SE_COLS;
    if(e->tick<e->view||e->tick>=(uint32_t)e->view+span)e->view=(uint16_t)(e->tick/span*span);
    if(e->pitch<e->low)e->low=e->pitch;
    if(e->pitch>=e->low+SE_ROWS)e->low=(uint8_t)(e->pitch-SE_ROWS+1);
    se_pick(e);
}
static int se_mload(se_motif *e,ss_store *s,uint16_t id,sm_note *buf,uint16_t cap){
    sm_motif m;sm_iter it;uint16_t i;int rc;
    if(e->dirty)return SS_BUSY;
    if(!s||!buf||!cap)return SS_BAD;
    if((rc=sm_mopen(s,id,&m)))return rc;
    if(m.count>cap)return SS_FULL;
    memset(e,0,sizeof *e);e->s=s;e->notes=buf;e->id=id;e->cap=cap;
    e->gen=s->cur.gen;e->bars=m.bars;e->grid=e->dur=120;e->vel=100;
    e->pitch=60;e->low=48;e->selected=SE_NO;
    if((rc=ss_read(s,m.rec.off+SO_HEAD,e->name,16)))return rc;
    sm_iter_init(&it,&m);
    for(i=0;i<m.count;i++)if((rc=sm_next(s,&it,&buf[i])))return rc;
    if(sm_next(s,&it,&(sm_note){0})!=SS_MISSING)return SS_BAD;
    e->n=m.count;se_mview(e);return SS_OK;
}
static void se_mmove(se_motif *e,int32_t time,int32_t pitch){
    int32_t last=(e->bars*SM_BAR-1)/e->grid;
    e->tick=(uint16_t)(se_clamp((int32_t)(e->tick/e->grid)+se_clamp(time,-32768,32767),0,last)*e->grid);
    e->pitch=(uint8_t)se_clamp((int32_t)e->pitch+se_clamp(pitch,-128,128),0,127);
    se_mview(e);
}
static int se_mgrid(se_motif *e,uint16_t grid){
    if(!grid||!sr_grid_ok(grid))return SS_BAD;
    e->grid=grid;e->tick=e->tick/grid*grid;
    e->view=(uint16_t)(e->tick/(grid*SE_COLS)*(grid*SE_COLS));
    se_mview(e);return SS_OK;
}
static void se_cycle(se_motif *e){
    unsigned i,j;if(!e->n)return;
    for(i=1;i<=e->n;i++){j=((unsigned)(e->selected==SE_NO?e->n-1:e->selected)+i)%e->n;
        if(se_note_hit(e,(uint16_t)j)){e->selected=(uint16_t)j;return;}}
}
static uint16_t se_note_start(const se_motif *e,int32_t off){
    return (uint16_t)se_clamp((int32_t)e->tick+off,0,e->bars*SM_BAR-1);
}
/* K1 duration ticks, K2 velocity, K4 signed fine offset from cursor grid.
 * Moving a selected note reorders the array and follows its new cell. */
static int se_mparam(se_motif *e,uint8_t knob,int32_t value){
    sm_note *n=e->selected<e->n?&e->notes[e->selected]:0;
    uint16_t end=e->bars*SM_BAR;
    if(!se_fresh(e->s,e->gen))return SS_BUSY;
    if(knob==1){
        e->dur=(uint16_t)se_clamp(value,1,end);
        if(n){n->dur=e->dur<end-n->start?e->dur:end-n->start;e->dirty=1;}
    }else if(knob==2){
        e->vel=(uint8_t)se_clamp(value,1,127);
        if(n){n->vel=e->vel;e->dirty=1;}
    }else if(knob==4){
        e->offset=(int16_t)se_clamp(value,-(int32_t)e->grid+1,(int32_t)e->grid-1);
        if(n){
            n->start=se_note_start(e,e->offset);
            if(n->dur>end-n->start)n->dur=end-n->start;
            e->tick=n->start/e->grid*e->grid;e->dirty=1;
            sr_sort(e->notes,e->n);se_mview(e);
        }
    }else return SS_BAD;
    return SS_OK;
}
/* Move selected note by a relative number of ticks (K4 detents),
 * preserving duration unless it reaches the motif end. Keep exact note
 * selection after sorting, even when crossing grid cells. */
static int se_mfine(se_motif *e,int32_t delta){
    sm_note n;unsigned i;uint16_t end=e->bars*SM_BAR;
    if(!se_fresh(e->s,e->gen))return SS_BUSY;
    delta=se_clamp(delta,-61440,61440);
    if(e->selected>=e->n)return se_mparam(e,4,(int32_t)e->offset+delta);
    n=e->notes[e->selected];
    n.start=(uint16_t)se_clamp((int32_t)n.start+delta,0,end-1);
    if(n.dur>end-n.start)n.dur=end-n.start;
    e->notes[e->selected]=n;e->dirty=1;sr_sort(e->notes,e->n);
    e->tick=n.start/e->grid*e->grid;se_mview(e);
    for(i=0;i<e->n;i++)if(!sr_less(e->notes[i],n)&&!sr_less(n,e->notes[i])){e->selected=(uint16_t)i;break;}
    e->offset=(int16_t)(n.start-e->tick);return SS_OK;
}
static int se_minsert(se_motif *e){
    sm_note n;uint16_t end=e->bars*SM_BAR;
    if(!se_fresh(e->s,e->gen))return SS_BUSY;
    if(e->selected!=SE_NO)return SS_BUSY;
    if(e->n==e->cap)return SS_FULL;
    n.start=se_note_start(e,e->offset);n.dur=e->dur<end-n.start?e->dur:end-n.start;
    n.pitch=e->pitch;n.vel=e->vel;e->notes[e->n++]=n;
    sr_sort(e->notes,e->n);e->dirty=1;se_pick(e);return SS_OK;
}
static int se_mdelete(se_motif *e){
    unsigned i;if(!se_fresh(e->s,e->gen))return SS_BUSY;
    if(e->selected>=e->n)return SS_MISSING;
    for(i=e->selected+1u;i<e->n;i++)e->notes[i-1]=e->notes[i];
    e->n--;e->dirty=1;se_pick(e);return SS_OK;
}
/* Confirmation is owned by UI. Page is entire time interval, ALL pitches. */
static int se_mclear(se_motif *e,int all,int confirmed){
    unsigned i,k=0;uint32_t hi=e->view+e->grid*SE_COLS;
    if(!confirmed||!se_fresh(e->s,e->gen))return SS_BUSY;
    for(i=0;i<e->n;i++){sm_note n=e->notes[i];
        if(!all&&(n.start>=hi||(uint32_t)n.start+n.dur<=e->view))e->notes[k++]=n;
    }
    if(k!=e->n){e->n=(uint16_t)k;e->dirty=1;}se_pick(e);return SS_OK;
}
static int se_msave(se_motif *e,uint16_t id,uint8_t *buf,uint32_t cap){
    int rc;so_rec r;
    if(!se_fresh(e->s,e->gen))return SS_BUSY;
    if(id!=e->id){rc=so_find(e->s,SO_MOTIF,id,&r);if(rc!=SS_MISSING)return rc?rc:SS_BUSY;}
    rc=sm_save_motif(e->s,id,e->name,e->bars,e->notes,e->n,buf,cap);
    if(!rc){e->id=id;e->gen=e->s->cur.gen;e->dirty=0;}return rc;
}
static void se_length(se_song *e){
    unsigned i;uint32_t end=0;
    for(i=0;i<e->n;i++){uint32_t x=(uint32_t)e->occ[i].bar+e->occ[i].bars;if(x>end)end=x;}
    e->length=(uint16_t)end;
    if(e->start>=end)e->start=end?(uint16_t)(end-1):0;
}
static int se_sload(se_song *e,ss_store *s,uint16_t id,se_occ *buf,uint16_t cap){
    sm_song song;sm_ref ref;sm_motif m;unsigned t,i;uint16_t bars;int rc;
    uint16_t pending=e->pending;
    if(e->dirty||e->audition||e->playing)return SS_BUSY;
    if(!s||!buf||!cap)return SS_BAD;
    if((rc=sm_sopen(s,id,&song))||(rc=sm_validate_song(s,&song,&bars)))return rc;
    {uint32_t n=0;for(t=0;t<6;t++)for(i=0;i<song.t[t].count;i++){
        if((rc=sm_ref_at(s,&song,t,(uint16_t)i,&ref)))return rc;
        if(!sm_hidden(s,ref))n++;
    }if(n>cap)return SS_FULL;}
    memset(e,0,sizeof *e);e->s=s;e->occ=buf;e->id=id;e->cap=cap;e->gen=s->cur.gen;e->bpm=song.bpm;e->play_count=song.play_count;
    if((rc=ss_read(s,song.rec.off+SO_HEAD,e->name,16)))return rc;
    for(t=0;t<6;t++){e->t[t]=song.t[t];e->patch[t]=song.patch[t];for(i=0;i<song.t[t].count;i++){
        if((rc=sm_ref_at(s,&song,t,(uint16_t)i,&ref)))return rc;
        if(sm_hidden(s,ref))continue;
        if((rc=sm_mopen(s,ref.id,&m)))return rc;
        buf[e->n++]=(se_occ){ref.bar,ref.id,m.bars,(uint8_t)t};
    }}
    if(pending&&sm_mopen(s,pending,&m)==SS_OK){
        if((rc=ss_read(s,m.rec.off+SO_HEAD,e->pending_name,16)))return rc;
        e->pending=pending;e->pending_bars=m.bars;
    }
    se_length(e);return SS_OK;
}
static void se_smove(se_song *e,int32_t bars,int32_t tracks){
    e->bar=(uint16_t)se_clamp((int32_t)e->bar+se_clamp(bars,-65535,65535),0,65534);
    e->track=(uint8_t)se_clamp((int32_t)e->track+se_clamp(tracks,-6,6),0,5);
    e->view=e->bar/SE_BARS*SE_BARS;
}
static int se_pending(se_song *e,uint16_t id){
    sm_motif m;int rc;
    if(!se_fresh(e->s,e->gen))return SS_BUSY;
    if((rc=sm_mopen(e->s,id,&m)))return rc;
    if((rc=ss_read(e->s,m.rec.off+SO_HEAD,e->pending_name,16)))return rc;
    e->pending_name[16]=0;e->pending=id;e->pending_bars=m.bars;return SS_OK;
}
static int se_seek(se_song *e,int32_t bar){
    if(bar<0||bar>=e->length)return SS_BAD;
    e->start=(uint16_t)bar;return SS_OK;
}
static uint16_t se_occ_at(const se_song *e){
    unsigned i;for(i=0;i<e->n;i++){se_occ o=e->occ[i];
        if(o.track==e->track&&o.bar<=e->bar&&(uint32_t)o.bar+o.bars>e->bar)return (uint16_t)i;}
    return SE_NO;
}
/* Pure placement check shared by insertion and its visual preview.
 * Never load motif records or mutate the arrangement from the renderer. */
static int se_splace(const se_song *e){
    uint32_t end=(uint32_t)e->bar+e->pending_bars;
    if(!e->pending||!e->pending_bars||end>65535)return SS_BAD;
    for(unsigned i=0;i<e->n;i++){se_occ o=e->occ[i];
        if(o.track==e->track&&o.bar<end&&(uint32_t)o.bar+o.bars>e->bar)return SS_BUSY;}
    return e->n==e->cap?SS_FULL:SS_OK;
}
static int se_sinsert(se_song *e){
    unsigned i,k;uint32_t end=(uint32_t)e->bar+e->pending_bars;int rc;
    if(!se_fresh(e->s,e->gen)||e->audition||e->playing)return SS_BUSY;
    if((rc=se_splace(e)))return rc;
    for(k=0;k<e->n;k++)if(e->occ[k].track>e->track||
        (e->occ[k].track==e->track&&e->occ[k].bar>e->bar))break;
    for(i=e->n;i>k;i--)e->occ[i]=e->occ[i-1];
    e->occ[k]=(se_occ){e->bar,e->pending,e->pending_bars,e->track};e->n++;
    e->dirty=1;se_length(e);e->bar=(uint16_t)(end>65534?65534:end);e->view=e->bar/SE_BARS*SE_BARS;return SS_OK;
}
static int se_sdelete(se_song *e){
    uint16_t at=se_occ_at(e);unsigned i;
    if(!se_fresh(e->s,e->gen)||e->audition||e->playing)return SS_BUSY;
    if(at==SE_NO)return SS_MISSING;
    for(i=at+1u;i<e->n;i++)e->occ[i-1]=e->occ[i];
    e->n--;e->dirty=1;se_length(e);return SS_OK;
}
static int se_sclear(se_song *e,int all,int confirmed){
    unsigned i,k=0;
    if(!confirmed||!se_fresh(e->s,e->gen)||e->audition||e->playing)return SS_BUSY;
    for(i=0;i<e->n;i++){se_occ o=e->occ[i];
        if(o.track!=e->track||(!all&&(o.bar>=(uint32_t)e->view+SE_BARS||(uint32_t)o.bar+o.bars<=e->view)))e->occ[k++]=o;
    }
    if(k!=e->n){e->n=(uint16_t)k;e->dirty=1;}se_length(e);return SS_OK;
}
/* Playback intents consumed by external transport adapter; no fake audio. */
enum {SE_ACT_NONE,SE_ACT_AUDITION,SE_ACT_STOP_AUDITION,SE_ACT_PLAY,SE_ACT_STOP,SE_ACT_RESTART};
/* Adapter reconfigures active audition when pending ID or track changes. */
static int se_octplus(se_song *e,int longpress){
    if(!se_fresh(e->s,e->gen))return SS_BUSY;
    if(e->audition){e->audition=0;return SE_ACT_STOP_AUDITION;}
    if(longpress){
        if(e->playing||!e->pending)return SS_BUSY;
        e->audition=1;return SE_ACT_AUDITION;
    }
    return se_sinsert(e);
}
static int se_play(se_song *e,int longpress){
    if(!se_fresh(e->s,e->gen))return SS_BUSY;
    if(!e->length)return SS_MISSING;
    e->audition=0;
    if(e->playing&&!longpress){e->playing=0;return SE_ACT_STOP;}
    e->playing=1;return longpress?SE_ACT_RESTART:SE_ACT_PLAY;
}
static int se_ssave(se_song *e,uint16_t id,uint8_t *buf,uint32_t cap){
    unsigned t,i=0;uint32_t pos=SM_SHEAD;int rc;so_rec r;
    if(!se_fresh(e->s,e->gen)||e->audition||e->playing)return SS_BUSY;
    if(!buf||cap<SM_SHEAD+4u*e->n+SM_PATCH_BYTES)return SS_FULL;
    if(id!=e->id){rc=so_find(e->s,SO_SONG,id,&r);if(rc!=SS_MISSING)return rc?rc:SS_BUSY;}
    memset(buf,0,SM_SHEAD);memcpy(buf,e->name,16);ss_p16(buf+16,e->bpm);
    for(t=0;t<6;t++){uint8_t *p=buf+20+t*8;uint16_t count=0;sm_track q=e->t[t];
        p[2]=q.channel;p[3]=(uint8_t)q.transpose;p[4]=q.mute;p[5]=q.preset;p[6]=q.volume;p[7]=q.pan;
        while(i<e->n&&e->occ[i].track==t){ss_p16(buf+pos,e->occ[i].bar);ss_p16(buf+pos+2,e->occ[i].id);pos+=4;i++;count++;}
        ss_p16(p,count);
    }
    if(i!=e->n)return SS_BAD;
    buf[18]=SM_PATCH_TAG;buf[19]=e->play_count;memcpy(buf+pos,e->patch,SM_PATCH_BYTES);pos+=SM_PATCH_BYTES;
    rc=sm_save_song(e->s,id,buf,pos);
    if(!rc){e->id=id;e->gen=e->s->cur.gen;e->dirty=0;}return rc;
}
/* Physical control mapping, independent of event scanner. Existing
 * numeric IDs only; no hidden empty slots. Bounds clamp (no wrap).
 * Controller consumes SS_BUSY as dirty-switch/transport conflict. */
enum {SE_K1=1,SE_K2,SE_K3,SE_K4,SE_SELECT,SE_ALGORITHM,SE_PRESET};
static int se_browse(ss_store *s,uint8_t type,uint16_t current,int32_t delta,uint16_t *id){
    int32_t steps=se_clamp(delta,-32,32);int rc;so_rec r;
    if(!id||!s||!s->ready)return SS_BAD;
    while(steps){
        uint32_t off=0;uint16_t best=0;
        while(off<SS_BYTES){
            if((rc=so_next(s,off,&r)))return rc;
            if(r.type==type&&!(type==SO_MOTIF&&r.id==s->cur.pending)){
                if(steps>0&&r.id>current&&(!best||r.id<best))best=r.id;
                if(steps<0&&r.id<current&&r.id>best)best=r.id;
            }
            off+=r.span;
        }
        if(!best)break;
        current=best;steps+=steps>0?-1:1;
    }
    if(!current)return SS_MISSING;
    *id=current;return SS_OK;
}
static int se_mknob(se_motif *e,uint8_t knob,int32_t steps){
    static const uint16_t grids[]={480,320,240,160,120,80,60,40};
    uint16_t id;unsigned i;int rc;sm_note *n=e->selected<e->n?&e->notes[e->selected]:0;
    if(!se_fresh(e->s,e->gen))return SS_BUSY;
    steps=se_clamp(steps,-32768,32767);
    if(!steps)return SS_OK;
    switch(knob){
    case SE_SELECT:se_mmove(e,steps,0);return SS_OK;
    case SE_ALGORITHM:se_mmove(e,0,steps);return SS_OK;
    case SE_PRESET:
        if((rc=se_browse(e->s,SO_MOTIF,e->id,steps,&id)))return rc;
        return id==e->id?SS_OK:se_mload(e,e->s,id,e->notes,e->cap);
    case SE_K1:return se_mparam(e,1,(n?n->dur:e->dur)+steps*(int32_t)(e->grid/4u));
    case SE_K2:return se_mparam(e,2,(n?n->vel:e->vel)+steps);
    case SE_K3:
        for(i=0;i<sizeof grids/sizeof *grids&&grids[i]!=e->grid;i++);
        return se_mgrid(e,grids[se_clamp((int32_t)i+steps,0,(int32_t)(sizeof grids/sizeof *grids)-1)]);
    case SE_K4:return se_mfine(e,steps);
    default:return SS_BAD;
    }
}
static int se_sknob(se_song *e,uint8_t knob,int32_t steps){
    uint16_t id;int rc;
    if(!se_fresh(e->s,e->gen))return SS_BUSY;
    if(!steps)return SS_OK;
    switch(knob){
    case SE_SELECT:se_smove(e,steps,0);return SS_OK;
    case SE_ALGORITHM:se_smove(e,0,steps);return SS_OK;
    case SE_PRESET:
        if((rc=se_browse(e->s,SO_MOTIF,e->pending,steps,&id)))return rc;
        return se_pending(e,id);
    case SE_K1:
        if(!e->length)return SS_MISSING;
        return se_seek(e,se_clamp((int32_t)e->start+se_clamp(steps,-65535,65535),0,e->length-1));
    case SE_K2:{
        unsigned mode=e->play_count>1?2:e->play_count;
        unsigned next=(unsigned)se_clamp((int32_t)mode+se_clamp(steps,-2,2),0,2);
        if(e->playing||e->audition)return SS_BUSY;
        if(next!=mode){e->play_count=(uint8_t)next;e->dirty=1;}return SS_OK;}
    case SE_K3:{
        uint8_t count;
        if(e->playing||e->audition)return SS_BUSY;
        if(e->play_count<2)return SS_OK;
        count=(uint8_t)se_clamp((int32_t)e->play_count+se_clamp(steps,-127,127),2,SM_PLAY_MAX);
        if(count!=e->play_count){e->play_count=count;e->dirty=1;}return SS_OK;}
    default:return SS_BAD;
    }
}
#endif
