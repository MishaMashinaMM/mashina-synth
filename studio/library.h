/* Library catalog and bounded-memory management queries.
 * Catalog stores caller-owned rows, not note data. No fixed object quota.
 * A page scan keeps only eight matching IDs. Usage scan counts references
 * in saved songs, excluding deletion barrier/tombstones. Run while stopped.
 */
#ifndef STUDIO_LIBRARY_H
#define STUDIO_LIBRARY_H
#include "edit.h"
#define SL_ROWS 8u
enum {SL_ALL,SL_USED,SL_UNUSED};
typedef struct {
    uint16_t id,bars,notes,bpm;
    uint32_t uses;
    char name[17];
} sl_row;
typedef struct {
    ss_store *s;uint32_t gen,total;
    uint16_t selected,first;
    uint8_t type,letter,bars,usage,n;
    sl_row row[SL_ROWS];
} sl_library;
/* A small navigation snapshot, independent of cached catalog rows. */
typedef struct {uint16_t selected,first;uint8_t letter,bars,usage,valid;} sl_view;
static void sl_remember(const sl_library *l,sl_view *v){
    *v=(sl_view){l->selected,l->first,l->letter,l->bars,l->usage,1};
}
typedef struct {uint32_t songs,refs;} sl_usage;
typedef struct {so_stats heap;uint32_t notes,refs;uint16_t visible_motifs;} sl_stats;
static int sl_uses(ss_store *s,uint16_t id,sl_usage *u){
    uint32_t off=0;so_rec r;sm_song song;sm_ref ref;unsigned t,i;int rc;
    memset(u,0,sizeof *u);
    if(!id||id==s->cur.pending)return SS_OK;
    while(off<SS_BYTES){
        if((rc=so_next(s,off,&r)))return rc;
        if(r.type==SO_SONG){
            uint32_t old=u->refs;
            if((rc=sm_sopen(s,r.id,&song)))return rc;
            for(t=0;t<6;t++)for(i=0;i<song.t[t].count;i++){
                if((rc=sm_ref_at(s,&song,t,(uint16_t)i,&ref)))return rc;
                if(ref.id==id&&!sm_hidden(s,ref))u->refs++;
            }
            if(u->refs!=old)u->songs++;
        }
        off+=r.span;
    }
    return SS_OK;
}
static int sl_row_read(ss_store *s,const so_rec *r,sl_row *v,int usage){
    int rc;sm_motif m;sm_song song;sl_usage u;
    memset(v,0,sizeof *v);v->id=r->id;
    if(r->type==SO_MOTIF){
        if((rc=sm_mopen(s,r->id,&m)))return rc;
        v->bars=m.bars;v->notes=m.count;
        if(usage){if((rc=sl_uses(s,r->id,&u)))return rc;v->uses=u.refs;}
    }else if(r->type==SO_SONG){
        if((rc=sm_sopen(s,r->id,&song))||(rc=sm_validate_song(s,&song,&v->bars)))return rc;
        v->bpm=song.bpm;
    }else return SS_BAD;
    return ss_read(s,r->off+SO_HEAD,v->name,16);
}
static int sl_match(const sl_library *l,const so_rec *r,sl_row *v){
    int rc;unsigned c;
    if(r->type!=l->type||(r->type==SO_MOTIF&&r->id==l->s->cur.pending))return SS_MISSING;
    if((rc=sl_row_read(l->s,r,v,l->type==SO_MOTIF&&l->usage!=SL_ALL)))return rc;
    c=(uint8_t)v->name[0];if(c>='a'&&c<='z')c-=32;
    if(l->letter&&c!=(unsigned)('A'+l->letter-1))return SS_MISSING;
    if(l->type==SO_MOTIF&&((l->bars&&v->bars!=l->bars)||
       (l->usage==SL_USED&&!v->uses)||(l->usage==SL_UNUSED&&v->uses)))return SS_MISSING;
    return SS_OK;
}
/* Page anchored to smallest qualifying ID >= first. If reverse is
 * true, keep the eight largest IDs <= first (previous page). */
static int sl_page(sl_library *l,uint16_t first,int reverse){
    uint32_t off=0;so_rec r;sl_row v;int rc;unsigned i,k;
    if(!l->s||!l->s->ready)return SS_IO;
    l->n=0;l->total=0;l->gen=l->s->cur.gen;
    while(off<SS_BYTES){
        if((rc=so_next(l->s,off,&r)))return rc;
        rc=sl_match(l,&r,&v);
        if(rc!=SS_OK&&rc!=SS_MISSING)return rc;
        if(!rc){
            l->total++;
            if((!reverse&&v.id>=first)||(reverse&&v.id<=first)){
                for(k=0;k<l->n&&l->row[k].id<v.id;k++);
                if(l->n<SL_ROWS){for(i=l->n;i>k;i--)l->row[i]=l->row[i-1];l->row[k]=v;l->n++;}
                else if(!reverse&&k<SL_ROWS){for(i=SL_ROWS-1;i>k;i--)l->row[i]=l->row[i-1];l->row[k]=v;}
                else if(reverse&&k){for(i=0;i+1<k;i++)l->row[i]=l->row[i+1];l->row[k-1]=v;}
            }
        }
        off+=r.span;
    }
    l->first=l->n?l->row[0].id:0;
    for(i=0;i<l->n&&l->row[i].id!=l->selected;i++);
    if(i==l->n)l->selected=l->n?(reverse?l->row[l->n-1].id:l->row[0].id):0;
    if(l->type==SO_MOTIF&&l->usage==SL_ALL)for(i=0;i<l->n;i++){
        sl_usage u;if((rc=sl_uses(l->s,l->row[i].id,&u)))return rc;l->row[i].uses=u.refs;
    }
    return SS_OK;
}
static int sl_open(sl_library *l,ss_store *s,uint8_t type){
    if(type!=SO_MOTIF&&type!=SO_SONG)return SS_BAD;
    memset(l,0,sizeof *l);l->s=s;l->type=type;return sl_page(l,1,0);
}
static int sl_restore(sl_library *l,ss_store *s,uint8_t type,const sl_view *v){
    int rc;
    if(!v->valid)return sl_open(l,s,type);
    memset(l,0,sizeof *l);l->s=s;l->type=type;
    l->selected=v->selected;l->letter=v->letter;l->bars=v->bars;l->usage=v->usage;
    rc=sl_page(l,v->first?v->first:1,0);
    if(!rc&&!l->n&&v->first)rc=sl_page(l,v->first,1);
    return rc;
}
static int sl_move(sl_library *l,int32_t steps,int groups){
    unsigned i;int rc;steps=se_clamp(steps,-32,32);
    if(!se_fresh(l->s,l->gen))return SS_BUSY;
    while(steps&&l->n){
        int dir=steps>0?1:-1;
        for(i=0;i<l->n&&l->row[i].id!=l->selected;i++);
        if(!groups&&dir>0&&i+1<l->n)l->selected=l->row[i+1].id;
        else if(!groups&&dir<0&&i>0&&i<l->n)l->selected=l->row[i-1].id;
        else{
            uint16_t edge=dir>0?l->row[l->n-1].id:l->row[0].id;
            if((dir>0&&edge==65535)||(dir<0&&edge==1))break;
            if((rc=sl_page(l,(uint16_t)(edge+dir),dir<0)))return rc;
            if(!l->n){if((rc=sl_page(l,edge,dir>0)))return rc;break;}
        }
        steps-=dir;
    }return SS_OK;
}
static int sl_knob(sl_library *l,uint8_t k,int32_t steps){
    steps=se_clamp(steps,-32,32);
    if(!se_fresh(l->s,l->gen))return SS_BUSY;
    if(k==SE_PRESET||k==SE_SELECT||k==SE_K1)return sl_move(l,steps,k==SE_K1);
    if(!steps)return SS_OK;
    if(k==SE_K2)l->letter=(uint8_t)se_clamp(l->letter+steps,0,26);
    else if(k==SE_K3&&l->type==SO_MOTIF)l->bars=(uint8_t)se_clamp(l->bars+steps,0,32);
    else if(k==SE_K4&&l->type==SO_MOTIF)l->usage=(uint8_t)se_clamp(l->usage+steps,0,2);
    else return SS_BAD;
    l->selected=0;return sl_page(l,1,0);
}
/* Next unused ID: scan a 256-ID bitmap at a time; no permanent directory
 * or ID count ceiling beyond on-disk 16-bit IDs. Pending IDs not reused. */
static int sl_free_id(ss_store *s,uint8_t type,uint16_t *id){
    uint32_t base;
    if(!s||!s->ready||!id||(type!=SO_MOTIF&&type!=SO_SONG))return SS_BAD;
    if(s->cur.pending)return SS_BUSY;
    for(base=0;base<65536u;base+=256){
        uint8_t bits[32]={0};uint32_t off=0;so_rec r;int rc;unsigned i;
        while(off<SS_BYTES){
            if((rc=so_next(s,off,&r)))return rc;
            if(r.type==type&&r.id>=base&&r.id<base+256u){i=r.id-base;bits[i/8]|=(uint8_t)(1u<<(i%8));}
            off+=r.span;
        }
        for(i=base?0:1;i<256;i++)if(!(bits[i/8]&(1u<<(i%8)))){*id=(uint16_t)(base+i);return SS_OK;}
    }return SS_FULL;
}
static int sl_measure(ss_store *s,sl_stats *v){
    uint32_t off=0;so_rec r;sm_motif m;sm_song song;sm_ref ref;unsigned t,i;int rc;
    memset(v,0,sizeof *v);
    if((rc=so_measure(s,&v->heap)))return rc;
    while(off<SS_BYTES){
        if((rc=so_next(s,off,&r)))return rc;
        if(r.type==SO_MOTIF&&r.id!=s->cur.pending){
            if((rc=sm_mopen(s,r.id,&m)))return rc;
            v->notes+=m.count;v->visible_motifs++;
        }else if(r.type==SO_SONG){
            if((rc=sm_sopen(s,r.id,&song)))return rc;
            for(t=0;t<6;t++)for(i=0;i<song.t[t].count;i++){
                if((rc=sm_ref_at(s,&song,t,(uint16_t)i,&ref)))return rc;
                if(!sm_hidden(s,ref))v->refs++;
            }
        }
        off+=r.span;
    }return SS_OK;
}
#endif
