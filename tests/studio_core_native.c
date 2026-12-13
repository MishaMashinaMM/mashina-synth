/* Target compile-only entry points; NOT linked or invoked by firmware. */
#define STUDIO_FREESTANDING 1
#include "../studio/record.h"
int studio_native_open(ss_store *s,ss_io io){return ss_open(s,io);}
int studio_native_format(ss_store *s,ss_io io){return ss_format(s,io);}
int studio_native_save_motif(ss_store *s,uint16_t id,const char *name,uint8_t bars,const sm_note *n,uint16_t count,uint8_t *b,uint32_t cap){return sm_save_motif(s,id,name,bars,n,count,b,cap);}
int studio_native_save_song(ss_store *s,uint16_t id,const uint8_t *b,uint32_t len){return sm_save_song(s,id,b,len);}
int studio_native_delete(ss_store *s,uint16_t id){return id?sm_delete_begin(s,id):sm_delete_step(s);}
int studio_native_reclaim(ss_store *s){return so_reclaim(s);}
int studio_native_delete_song(ss_store *s,uint16_t id){return so_delete_song(s,id);}
int studio_native_start(sp_player *p,ss_store *s,uint16_t id,uint16_t bar,sp_sink sink,void *ctx){return sp_start(p,s,id,bar,sink,ctx);}
int studio_native_elapsed(sp_player *p,uint32_t us){return sp_elapsed(p,us);}
void studio_native_stop(sp_player *p){sp_stop(p);}
unsigned studio_native_state_bytes(void){return sizeof(ss_store)+sizeof(sp_player);}
int studio_native_index(ss_store *s,ss_index_entry *entries,uint16_t cap){return so_index_build(s,entries,cap);}
int studio_native_compact(ss_store *s,uint8_t *buf,uint32_t cap){return so_compact_step(s,buf,cap);}
int studio_native_compact_song(ss_store *s,uint16_t id,uint8_t *buf,uint32_t cap){return sm_compact_song(s,id,buf,cap);}
int studio_native_measure(ss_store *s,so_stats *stats){return so_measure(s,stats);}
int studio_native_rec_start(sr_rec *r,ss_store *s,const sr_config *cfg,sm_note *a,sm_note *b,uint16_t cap,sp_sink sink,void *ctx){return sr_start(r,s,cfg,a,b,cap,sink,ctx);}
int studio_native_rec_input(sr_rec *r,uint32_t tick,uint16_t source,uint8_t ch,uint8_t p,uint8_t v){return sr_input(r,tick,source,ch,p,v);}
int studio_native_rec_elapsed(sr_rec *r,uint32_t us){return sr_elapsed(r,us);}
void studio_native_rec_stop(sr_rec *r){sr_stop(r);}
void studio_native_rec_cancel(sr_rec *r){sr_cancel(r);}
int studio_native_rec_take(sr_rec *r,uint8_t which,const sm_note **notes,uint16_t *count){return sr_take(r,which,notes,count);}
int studio_native_rec_save(sr_rec *r,uint8_t which,const char *name,uint8_t *buf,uint32_t cap){return sr_save(r,which,name,buf,cap);}
unsigned studio_native_rec_bytes(void){return sizeof(sr_rec);}
int studio_native_rec_release_source(sr_rec *r,uint32_t tick,uint16_t source){return sr_release_source(r,tick,source);}
