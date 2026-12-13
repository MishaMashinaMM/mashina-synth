/* Target compile-only entry points; NOT linked or invoked by firmware. */
#define STUDIO_FREESTANDING 1
#include "../studio/app.h"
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
int studio_native_mload(se_motif *e,ss_store *s,uint16_t id,sm_note *buf,uint16_t cap){return se_mload(e,s,id,buf,cap);}
int studio_native_mknob(se_motif *e,uint8_t k,int32_t d){return se_mknob(e,k,d);}
int studio_native_medit(se_motif *e,int op,int confirm){
    if(op==0)return se_minsert(e);
    if(op==1)return se_mdelete(e);
    if(op==2||op==3)return se_mclear(e,op==3,confirm);
    if(op==4){se_cycle(e);return SS_OK;}
    return SS_BAD;
}
int studio_native_msave(se_motif *e,uint16_t id,uint8_t *buf,uint32_t cap){return se_msave(e,id,buf,cap);}
int studio_native_sload(se_song *e,ss_store *s,uint16_t id,se_occ *buf,uint16_t cap){return se_sload(e,s,id,buf,cap);}
int studio_native_sknob(se_song *e,uint8_t k,int32_t d){return se_sknob(e,k,d);}
int studio_native_sedit(se_song *e,int op,int confirm){
    if(op==0||op==1)return se_octplus(e,op==1);
    if(op==2)return se_sdelete(e);
    if(op==3||op==4)return se_sclear(e,op==4,confirm);
    if(op==5||op==6)return se_play(e,op==6);
    return SS_BAD;
}
int studio_native_ssave(se_song *e,uint16_t id,uint8_t *buf,uint32_t cap){return se_ssave(e,id,buf,cap);}
void studio_native_mdraw(const se_canvas *c,const se_motif *e,uint32_t tick,int drum){sd_motif(c,e,tick,drum);}
void studio_native_sdraw(const se_canvas *c,const se_song *e,uint32_t bar){sd_song(c,e,bar);}
int studio_native_library(sl_library *l,ss_store *s,uint8_t type){return sl_open(l,s,type);}
int studio_native_library_knob(sl_library *l,uint8_t k,int32_t d){return sl_knob(l,k,d);}
int studio_native_stats(ss_store *s,sl_stats *v){return sl_measure(s,v);}
void studio_native_manager(sg_manager *g,ss_store *s,sm_note *n,uint16_t nc,se_occ *o,uint16_t oc,uint8_t *b,uint32_t bc){sg_init(g,s,n,nc,o,oc,b,bc);}
int studio_native_request(sg_manager *g,uint8_t type,uint16_t id,int create){return sg_request(g,type,id,create);}
int studio_native_manage(sg_manager *g,uint8_t op){return sg_action(g,op);}
int studio_native_resolve(sg_manager *g,uint8_t op){return sg_resolve(g,op);}
int studio_native_confirm(sg_manager *g,int yes){return sg_delete_confirm(g,yes);}
int studio_native_cleanup(sg_manager *g){return sg_cleanup(g);}
void studio_native_name_knob(sg_manager *g,int32_t pos,int32_t ch){sg_name_move(g,pos);sg_name_char(g,ch);}
int studio_native_name_finish(sg_manager *g,int yes){return sg_name_finish(g,yes);}
void studio_native_ru_init(ru_ui *u,ss_store *s,sr_rec *r,sm_note *a,sm_note *b,uint16_t cap,sp_sink sink,void *ctx){ru_init(u,s,r,a,b,cap,sink,ctx);}
int studio_native_ru_knob(ru_ui *u,uint8_t k,int32_t d){return ru_knob(u,k,d);}
int studio_native_ru_song(ru_ui *u,const se_song *e,uint16_t mid){return ru_from_song(u,e,mid);}
int studio_native_ru_arm(ru_ui *u){return ru_arm(u);}
int studio_native_ru_play(ru_ui *u){return ru_play(u);}
int studio_native_ru_page(ru_ui *u,uint8_t page){return ru_page(u,page);}
int studio_native_ru_elapsed(ru_ui *u,uint32_t us){return ru_elapsed(u,us);}
int studio_native_ru_input(ru_ui *u,uint32_t tick,uint16_t src,uint8_t ch,uint8_t p,uint8_t v){return ru_input(u,tick,src,ch,p,v);}
int studio_native_ru_take(ru_ui *u,uint8_t which){return ru_select_take(u,which);}
int studio_native_ru_review(ru_ui *u,uint8_t op,int confirm,se_motif *e,sm_note *b,uint16_t cap){return ru_review(u,op,confirm,e,b,cap);}
void studio_native_library_draw(const se_canvas *c,const sl_library *l){sd_library(c,l);}
void studio_native_rec_draw(const se_canvas *c,const ru_ui *u){sd_rec(c,u);sd_review(c,u);}
void studio_native_stats_draw(const se_canvas *c,const sl_stats *v){sd_storage(c,v);}
void studio_native_modal_draw(const se_canvas *c,const sg_manager *g,unsigned op){sd_menu(c,g,op);sd_modal(c,g);}
int studio_native_clear(sg_manager *g){return sg_clear_begin(g);}
int studio_native_modal_knob(sg_manager *g,uint8_t k,int32_t d){return sg_modal_knob(g,k,d);}
int studio_native_modal_button(sg_manager *g,int plus){return sg_modal_button(g,plus);}
int studio_native_app_init(sa_app *a,ss_store *s,sp_sink sink,void *ctx){return sa_init(a,s,sink,ctx);}
int studio_native_app_key(sa_app *a,uint8_t k,int hold){return sa_key(a,k,hold);}
int studio_native_app_knob(sa_app *a,uint8_t k,int32_t d){return sa_knob(a,k,d);}
int studio_native_app_elapsed(sa_app *a,uint32_t us){return sa_elapsed(a,us);}
int studio_native_app_input(sa_app *a,uint16_t src,uint8_t ch,uint8_t p,uint8_t v){return sa_input(a,src,ch,p,v);}
void studio_native_app_draw(const sa_app *a,const se_canvas *c){sa_draw(a,c);}
unsigned studio_native_app_bytes(void){return sizeof(sa_app);}
