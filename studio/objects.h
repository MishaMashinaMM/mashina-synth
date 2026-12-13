/* Packed variable-sized object heap on the sector store. No fixed slots.
 * Record header 12 B: extent bytes, payload bytes, ID, type, marker.
 * Free extents can be reused, adjacent free extents coalesce on allocation.
 * A virgin FF tail is free. All mutations use a single ss_apply commit.
 * No compaction yet; fragmented/full or oversized transactions return FULL.
 */
#ifndef STUDIO_OBJECTS_H
#define STUDIO_OBJECTS_H
#include "store.h"
#define SO_HEAD 12u
#define SO_MOTIF 1u
#define SO_SONG 2u
#define SO_FREE 0u
#define SO_TAG 0xA7u
typedef struct {uint32_t off,span,len;uint16_t id;uint8_t type;} so_rec;
static void so_header(uint8_t *b,uint32_t span,uint32_t len,uint16_t id,uint8_t type){
    ss_p32(b,span);ss_p32(b+4,len);ss_p16(b+8,id);b[10]=type;b[11]=SO_TAG;
}
static int so_next(ss_store *s,uint32_t off,so_rec *r){
    uint8_t b[SO_HEAD];int rc;
    if(off==SS_BYTES)return SS_MISSING;
    if(off>SS_BYTES-SO_HEAD)return SS_BAD;
    if((rc=ss_read(s,off,b,sizeof b)))return rc;
    r->off=off;r->span=ss_u32(b);r->len=ss_u32(b+4);r->id=ss_u16(b+8);r->type=b[10];
    if(r->span==0xffffffffu){
        unsigned i;for(i=0;i<sizeof b;i++)if(b[i]!=255)return SS_BAD;
        r->span=SS_BYTES-off;r->len=0;r->id=0;r->type=SO_FREE;return SS_OK;
    }
    if(b[11]!=SO_TAG||r->span<SO_HEAD||(r->span&3u)||r->span>SS_BYTES-off||
       r->len>r->span-SO_HEAD||r->type>SO_SONG||
       (r->type?(!r->id):(r->id||r->len)))return SS_BAD;
    return SS_OK;
}
static int so_find_raw(ss_store *s,uint8_t type,uint16_t id,so_rec *r){
    uint32_t off=0;int rc;
    while(off<SS_BYTES){
        if((rc=so_next(s,off,r)))return rc;
        if(r->type==type&&r->id==id)return SS_OK;
        off+=r->span;
    }return SS_MISSING;
}
static int so_find(ss_store *s,uint8_t type,uint16_t id,so_rec *r){
    if(!type||type>SO_SONG||!id)return SS_BAD;
    if(type==SO_MOTIF&&s->cur.pending==id)return SS_MISSING;
    return so_find_raw(s,type,id,r);
}
/* Find contiguous free span (including neighboring free headers). */
static int so_space(ss_store *s,uint32_t need,so_rec *r){
    uint32_t off=0,start=0,total=0;int rc;so_rec q;
    while(off<SS_BYTES){
        if((rc=so_next(s,off,&q)))return rc;
        if(q.type==SO_FREE){
            if(!total)start=off;
            total+=q.span;
            if(total>=need){r->off=start;r->span=total;return SS_OK;}
        }else total=0;
        off+=q.span;
    }return SS_FULL;
}
static int so_put_internal(ss_store *s,uint8_t type,uint16_t id,const void *data,uint32_t len,int cleanup){
    so_rec old,slot;int rc,has;uint32_t need,remain;uint8_t h[SO_HEAD],tail[SO_HEAD],gone[SO_HEAD];
    ss_patch p[4];unsigned n=0;
    if(!type||type>SO_SONG||!id||len>SS_BYTES-SO_HEAD||(!data&&len))return SS_BAD;
    if(s->cur.pending&&(!cleanup||type!=SO_SONG))return SS_BUSY;
    need=(SO_HEAD+len+3u)&~3u;
    rc=so_find_raw(s,type,id,&old);has=rc==SS_OK;if(rc!=SS_OK&&rc!=SS_MISSING)return rc;
    if(has&&old.span>=need)slot=old;
    else if((rc=so_space(s,need,&slot)))return rc;
    remain=slot.span-need;if(remain<SO_HEAD){need=slot.span;remain=0;}
    so_header(h,need,len,id,type);p[n++]=(ss_patch){slot.off,SO_HEAD,h};
    if(len)p[n++]=(ss_patch){slot.off+SO_HEAD,len,data};
    if(remain){so_header(tail,remain,0,0,SO_FREE);p[n++]=(ss_patch){slot.off+need,SO_HEAD,tail};}
    if(has&&old.off!=slot.off){
        so_header(gone,old.span,0,0,SO_FREE);p[n++]=(ss_patch){old.off,SO_HEAD,gone};
    }
    return ss_apply(s,p,n,0,s->cur.pending);
}
static int so_put(ss_store *s,uint8_t type,uint16_t id,const void *data,uint32_t len){
    return so_put_internal(s,type,id,data,len,0);
}
static int so_free_rec(ss_store *s,const so_rec *r){
    uint8_t h[SO_HEAD];ss_patch p;
    so_header(h,r->span,0,0,SO_FREE);p=(ss_patch){r->off,SO_HEAD,h};
    return ss_apply(s,&p,1,0,s->cur.pending);
}
static int so_delete_song(ss_store *s,uint16_t id){
    so_rec r;int rc;if(s->cur.pending)return SS_BUSY;
    if((rc=so_find(s,SO_SONG,id,&r)))return rc;
    return so_free_rec(s,&r);
}
/* Reclaim complete logical pages contained in free extents. Header page
 * remains mapped; the scanner skips stale interior bytes. Bounded RAM. */
static int so_reclaim(ss_store *s){
    uint32_t off=0;uint64_t mask=0;so_rec r;int rc;
    while(off<SS_BYTES){
        if((rc=so_next(s,off,&r)))return rc;
        if(r.type==SO_FREE){
            uint32_t l=(off+SO_HEAD+SS_PAGE-1)/SS_PAGE;
            for(;l<(off+r.span)/SS_PAGE;l++)if(s->cur.map[l]!=SS_NONE)mask|=(uint64_t)1<<l;
        }off+=r.span;
    }
    return mask?ss_apply(s,0,0,mask,s->cur.pending):SS_OK;
}
#endif
