/* Contextual SAVE and dirty-switch state machine. Only one active editor
 * at a time; caller-owned workspaces can be shared with REC when idle.
 * Modal decisions are explicit; default action is always CANCEL.
 */
#ifndef STUDIO_MANAGE_H
#define STUDIO_MANAGE_H
#include "library.h"
enum {SG_SAVE,SG_SAVE_NEW,SG_RENAME,SG_CREATE,SG_DELETE,SG_CANCEL};
enum {SG_MODAL_NONE,SG_MODAL_DIRTY,SG_MODAL_DELETE,SG_MODAL_NAME,SG_MODAL_CLEAR};
enum {SG_SWITCH_SAVE,SG_SWITCH_DISCARD,SG_SWITCH_CANCEL};
typedef struct {
    ss_store *s;sm_note *notes;se_occ *occ;uint8_t *scratch;
    uint16_t note_cap,occ_cap;uint32_t scratch_cap;
    se_motif m;se_song song;
    uint8_t type,modal,target_type,target_new,name_op,choice,delete_type;
    uint16_t target_id,delete_id;uint32_t delete_gen;
    sl_usage affected;uint32_t clear_page,clear_all;char name[17];uint8_t cursor;
} sg_manager;
static void sg_init(sg_manager *g,ss_store *s,sm_note *notes,uint16_t nc,
                    se_occ *occ,uint16_t oc,uint8_t *scratch,uint32_t sc){
    memset(g,0,sizeof *g);g->s=s;g->notes=notes;g->note_cap=nc;
    g->occ=occ;g->occ_cap=oc;g->scratch=scratch;g->scratch_cap=sc;
}
static int sg_dirty(const sg_manager *g){return g->type==SO_MOTIF?g->m.dirty:g->type==SO_SONG?g->song.dirty:0;}
static int sg_busy(const sg_manager *g){return g->type==SO_SONG&&(g->song.playing||g->song.audition);}
static uint16_t sg_id(const sg_manager *g){return g->type==SO_MOTIF?g->m.id:g->type==SO_SONG?g->song.id:0;}
static int sg_type_ok(uint8_t t){return t==SO_MOTIF||t==SO_SONG;}
static uint32_t sg_gen(const sg_manager *g){return g->type==SO_MOTIF?g->m.gen:g->song.gen;}
static void sg_name_copy(char *out,const char *name){
    unsigned i=0;if(name)while(i<16&&name[i]){char c=name[i];out[i++]=(c>=32&&c<=126)?c:'?';}
    while(i<17)out[i++]=0;
}
static int sg_save(sg_manager *g,int copy){
    uint16_t id=sg_id(g);int rc;
    if(!id||sg_busy(g)||!se_fresh(g->s,sg_gen(g)))return SS_BUSY;
    if(copy&&(rc=sl_free_id(g->s,g->type,&id)))return rc;
    return g->type==SO_MOTIF?se_msave(&g->m,id,g->scratch,g->scratch_cap):
        se_ssave(&g->song,id,g->scratch,g->scratch_cap);
}
static int sg_load(sg_manager *g,uint8_t type,uint16_t id,int create){
    int rc;uint16_t pending=g->song.pending;
    if(!sg_type_ok(type)||!g->s||!g->s->ready)return SS_BAD;
    if(g->s->cur.pending||sg_busy(g))return SS_BUSY;
    if(create){
        if((rc=sl_free_id(g->s,type,&id)))return rc;
        if(type==SO_MOTIF){
            se_motif *e=&g->m;memset(e,0,sizeof *e);
            e->s=g->s;e->notes=g->notes;e->cap=g->note_cap;e->id=id;e->gen=g->s->cur.gen;
            e->bars=1;e->grid=e->dur=120;e->vel=100;e->pitch=60;e->low=48;e->selected=SE_NO;
            sg_name_copy(e->name,"NEW MOTIF");e->dirty=1;
        }else{
            se_song *e=&g->song;unsigned t;memset(e,0,sizeof *e);
            e->s=g->s;e->occ=g->occ;e->cap=g->occ_cap;e->id=id;e->gen=g->s->cur.gen;e->bpm=120;
            for(t=0;t<6;t++){e->t[t].channel=(uint8_t)(t==5?10:t+1);e->t[t].volume=100;e->t[t].pan=64;st_default(&e->patch[t],t,0);}
            sg_name_copy(e->name,"NEW SONG");e->dirty=1;
            if(pending)se_pending(e,pending);
        }
    }else if(type==SO_MOTIF){
        g->m.dirty=0;if((rc=se_mload(&g->m,g->s,id,g->notes,g->note_cap)))return rc;
    }else{
        g->song.dirty=0;if((rc=se_sload(&g->song,g->s,id,g->occ,g->occ_cap)))return rc;
    }
    g->type=type;g->modal=SG_MODAL_NONE;return SS_OK;
}
/* Request open/new, including from library selection. Dirty original
 * remains intact until user chooses SAVE or DISCARD. */
static int sg_request(sg_manager *g,uint8_t type,uint16_t id,int create){
    so_rec r;int rc;
    if(!sg_type_ok(type)||(!create&&!id))return SS_BAD;
    if(g->modal||sg_busy(g))return SS_BUSY;
    if(!create){
        /* Reopening the current unsaved editor must not require a flash object. */
        if(g->type==type&&sg_id(g)==id)return SS_OK;
        if((rc=so_find(g->s,type,id,&r)))return rc;
        /* Preflight target capacity before asking to discard anything. */
        if(type==SO_MOTIF){sm_motif m;if((rc=sm_mopen(g->s,id,&m)))return rc;if(m.count>g->note_cap)return SS_FULL;}
        else {sm_song song;sm_ref ref;unsigned t,i;uint32_t count=0;
            if((rc=sm_sopen(g->s,id,&song)))return rc;
            for(t=0;t<6;t++)for(i=0;i<song.t[t].count;i++){
                if((rc=sm_ref_at(g->s,&song,t,(uint16_t)i,&ref)))return rc;
                if(!sm_hidden(g->s,ref))count++;
            }if(count>g->occ_cap)return SS_FULL;
        }
    }
    if(sg_dirty(g)){
        g->target_type=type;g->target_id=id;g->target_new=(uint8_t)!!create;g->modal=SG_MODAL_DIRTY;g->choice=SG_SWITCH_CANCEL;
        return SS_BUSY;
    }
    return sg_load(g,type,id,create);
}
static int sg_resolve(sg_manager *g,uint8_t choice){
    int rc;
    if(g->modal!=SG_MODAL_DIRTY||choice>SG_SWITCH_CANCEL)return SS_BAD;
    if(choice==SG_SWITCH_CANCEL){g->modal=SG_MODAL_NONE;return SS_OK;}
    if(choice==SG_SWITCH_SAVE){if((rc=sg_save(g,0)))return rc;}
    else if(!se_fresh(g->s,sg_gen(g)))return SS_BUSY;
    if(g->type==SO_MOTIF)g->m.dirty=0;else g->song.dirty=0;
    rc=sg_load(g,g->target_type,g->target_id,g->target_new);
    return rc;
}
/* Name modal stages edits; cancel never changes actual name. */
static int sg_name_begin(sg_manager *g,int copy){
    if(!g->type||g->modal||sg_busy(g))return SS_BUSY;
    sg_name_copy(g->name,g->type==SO_MOTIF?g->m.name:g->song.name);
    g->cursor=0;g->name_op=(uint8_t)(copy?SG_SAVE_NEW:SG_RENAME);g->modal=SG_MODAL_NAME;return SS_OK;
}
static void sg_name_move(sg_manager *g,int32_t d){
    if(g->modal==SG_MODAL_NAME)g->cursor=(uint8_t)se_clamp(g->cursor+se_clamp(d,-16,16),0,15);
}
static void sg_name_char(sg_manager *g,int32_t d){
    unsigned i;int c;
    if(g->modal!=SG_MODAL_NAME)return;
    for(i=0;i<g->cursor;i++)if(!g->name[i])g->name[i]=' ';
    c=(uint8_t)g->name[g->cursor];if(c<32||c>126)c=32;
    g->name[g->cursor]=(char)se_clamp(c+se_clamp(d,-95,95),32,126);
}
static int sg_name_finish(sg_manager *g,int confirm){
    char old[17],*name;uint8_t dirty;int rc;unsigned i,nonblank=0;
    if(g->modal!=SG_MODAL_NAME)return SS_BAD;
    if(!confirm){g->modal=SG_MODAL_NONE;return SS_OK;}
    for(i=0;i<16&&g->name[i];i++)if(g->name[i]!=' ')nonblank=1;
    if(!nonblank)return SS_BAD;
    name=g->type==SO_MOTIF?g->m.name:g->song.name;dirty=(uint8_t)sg_dirty(g);
    sg_name_copy(old,name);sg_name_copy(name,g->name);
    if(g->type==SO_MOTIF)g->m.dirty=1;else g->song.dirty=1;
    if(g->name_op==SG_SAVE_NEW){
        rc=sg_save(g,1);
        if(rc){sg_name_copy(name,old);if(g->type==SO_MOTIF)g->m.dirty=dirty;else g->song.dirty=dirty;return rc;}
    }
    g->modal=SG_MODAL_NONE;return SS_OK;
}
static int sg_delete_begin(sg_manager *g){
    int rc;so_rec r;
    if(!g->type||g->modal||sg_dirty(g)||sg_busy(g)||!se_fresh(g->s,sg_gen(g)))return SS_BUSY;
    if((rc=so_find(g->s,g->type,sg_id(g),&r)))return rc;
    memset(&g->affected,0,sizeof g->affected);
    if(g->type==SO_MOTIF&&(rc=sl_uses(g->s,sg_id(g),&g->affected)))return rc;
    g->delete_id=sg_id(g);g->delete_type=g->type;g->delete_gen=g->s->cur.gen;g->modal=SG_MODAL_DELETE;g->choice=1;return SS_OK;
}
static int sg_delete_confirm(sg_manager *g,int confirm){
    int rc;
    if(g->modal!=SG_MODAL_DELETE)return SS_BAD;
    if(!confirm){g->modal=SG_MODAL_NONE;return SS_OK;}
    if(!se_fresh(g->s,g->delete_gen)||sg_id(g)!=g->delete_id)return SS_BUSY;
    rc=g->type==SO_MOTIF?sm_delete_begin(g->s,g->delete_id):so_delete_song(g->s,g->delete_id);
    if(rc)return rc;
    if(g->type==SO_MOTIF&&g->song.pending==g->delete_id){
        g->song.pending=0;g->song.pending_bars=0;g->song.pending_name[0]=0;
    }
    g->type=0;g->modal=SG_MODAL_NONE;return SS_OK;
}
static int sg_cleanup(sg_manager *g){
    if(!g->s->cur.pending)return SS_OK;
    if(g->type||g->modal)return SS_BUSY;
    return sm_delete_step(g->s);
}
static int sg_action(sg_manager *g,uint8_t action){
    if(!g->type||g->modal)return SS_BUSY;
    switch(action){
    case SG_SAVE:return sg_save(g,0);
    case SG_SAVE_NEW:return sg_name_begin(g,1);
    case SG_RENAME:return sg_name_begin(g,0);
    case SG_CREATE:return sg_request(g,g->type,0,1);
    case SG_DELETE:return sg_delete_begin(g);
    case SG_CANCEL:return SS_OK;
    default:return SS_BAD;
    }
}
/* Long OCT-: count intersecting items first, including continuation
 * spillover. No mutation until selection and confirmation. */
static int sg_clear_begin(sg_manager *g){
    unsigned i;
    if(!g->type||g->modal||sg_busy(g)||!se_fresh(g->s,sg_gen(g)))return SS_BUSY;
    g->clear_page=g->clear_all=0;memset(&g->affected,0,sizeof g->affected);
    if(g->type==SO_MOTIF){
        se_motif *e=&g->m;uint32_t hi=(uint32_t)e->view+e->grid*SE_COLS;int rc;
        for(i=0;i<e->n;i++){
            sm_note n=e->notes[i];g->clear_all++;
            if(n.start<hi&&(uint32_t)n.start+n.dur>e->view)g->clear_page++;
        }
        if((rc=sl_uses(g->s,e->id,&g->affected)))return rc;
    }else{
        se_song *e=&g->song;
        for(i=0;i<e->n;i++){se_occ o=e->occ[i];if(o.track==e->track){
            g->clear_all++;if(o.bar<(uint32_t)e->view+SE_BARS&&(uint32_t)o.bar+o.bars>e->view)g->clear_page++;
        }}
    }
    g->choice=2;g->modal=SG_MODAL_CLEAR;return SS_OK;
}
static int sg_clear_finish(sg_manager *g,int plus){
    int rc;
    if(g->modal!=SG_MODAL_CLEAR)return SS_BAD;
    if(!plus||g->choice==2){g->modal=SG_MODAL_NONE;return SS_OK;}
    rc=g->type==SO_MOTIF?se_mclear(&g->m,g->choice==1,1):se_sclear(&g->song,g->choice==1,1);
    if(!rc)g->modal=SG_MODAL_NONE;
    return rc;
}
/* Physical modal adapter: OCT+ confirms selected option, OCT- always
 * cancels. Delete default is CANCEL, never destructive by default. */
static int sg_modal_knob(sg_manager *g,uint8_t k,int32_t steps){
    if(g->modal==SG_MODAL_NAME){
        if(k==SE_SELECT)sg_name_move(g,steps);
        else if(k==SE_K1)sg_name_char(g,steps);else return SS_BAD;
        return SS_OK;
    }
    if(k!=SE_SELECT&&k!=SE_K1)return SS_BAD;
    if(g->modal==SG_MODAL_DIRTY||g->modal==SG_MODAL_CLEAR)g->choice=(uint8_t)se_clamp(g->choice+se_clamp(steps,-3,3),0,2);
    else if(g->modal==SG_MODAL_DELETE)g->choice=(uint8_t)se_clamp(g->choice+se_clamp(steps,-1,1),0,1);
    else return SS_BAD;
    return SS_OK;
}
static int sg_modal_button(sg_manager *g,int plus){
    if(g->modal==SG_MODAL_DIRTY)return sg_resolve(g,plus?g->choice:SG_SWITCH_CANCEL);
    if(g->modal==SG_MODAL_DELETE)return sg_delete_confirm(g,plus&&g->choice==0);
    if(g->modal==SG_MODAL_NAME)return sg_name_finish(g,plus);
    if(g->modal==SG_MODAL_CLEAR)return sg_clear_finish(g,plus);
    return SS_BAD;
}
#endif
