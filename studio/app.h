/* Unified STUDIO controller, portable UI/transport/storage. All operations
 * serialized by host. Shared editor/REC workspaces; no HAL or LCD driver.
 * User data changes only via explicit saves and confirmed deletion.
 */
#ifndef STUDIO_APP_H
#define STUDIO_APP_H
#include "panel_draw.h"
#define SA_CAP 1024u
enum {SA_MOTIF,SA_SONG,SA_REC,SA_LIBRARY_M,SA_LIBRARY_S,SA_STORAGE,SA_SAVE,SA_MIX,SA_INST,SA_ROUTE,SA_OSC,SA_FILTER,SA_ENV,SA_LFO,SA_FX,SA_MONITOR,SA_HOME,SA_SYSTEM};
enum {SA_EDIT=1,SA_SEQ,SA_REC_KEY,SA_SAVE_KEY,SA_GLO,SA_PLAY,SA_PLUS,SA_MINUS,SA_BACK,SA_RETRY,SA_CYCLE,SA_SEL,SA_ROUTING,SA_ENV_KEY,SA_LFO_KEY,SA_FX_KEY};
typedef union {sm_note notes[SA_CAP];se_occ occ[SA_CAP];} sa_edit_memory;
typedef union {sm_note take[SA_CAP];uint8_t bytes[SM_SHEAD+6u*SA_CAP];} sa_aux_memory;
typedef struct {
    ss_store *s;sg_manager g;sl_library lib;sl_view library_view[2];sl_stats stats;
    sa_edit_memory work;sa_aux_memory aux;
    sr_rec recorder;ru_ui ru;sp_player player;
    uint16_t preview_n,preview_id;uint8_t preview_bars;
    uint16_t last_motif,last_song;
    sm_track standalone[6];st_patch standalone_patch[6];
    uint16_t ref_base[6];
    sp_sink sink,ram_sink;void *ctx;
    int (*song_begin)(sp_player *,ss_store *,const sm_song *,uint16_t,uint16_t,sp_ref_source,void *);
    void (*song_cancel)(void);
    uint32_t song_display_tick,song_display_pass;
    uint32_t monitor_steals,monitor_late,monitor_faults;
    uint16_t monitor_queued,monitor_cpu;
    uint8_t monitor_voices[6],monitor_from,monitor_cores;
    uint32_t transport_serial,motif_revision;
    uint16_t song_start;
    uint8_t song_remaining,song_infinite,motif_pending;
    uint8_t page,sel_page,glo_page,home_from,menu_from,menu_choice,monitor,loop,rec_after,back_after,review_choice;
    const char *version;
    int8_t keyboard_oct;
    int error;
} sa_app;
static uint8_t sa_edit_page(const sa_app *a){return a->g.type==SO_SONG?SA_SONG:SA_MOTIF;}
static int sa_running(const sa_app *a){return a->player.running||(a->g.type==SO_SONG&&a->g.song.playing)||ru_active(&a->ru);}
static int sa_locked(const sa_app *a){return sa_running(a)||a->recorder.state==SR_REVIEW;}
static sm_track sa_track(const sa_app *a,unsigned track){
    if(a->g.type==SO_SONG)return a->g.song.t[track];
    if(a->page==SA_REC&&ru_active(&a->ru)&&a->recorder.cfg.back_song)return a->recorder.back_song.t[track];
    return a->standalone[track];
}
static const st_patch *sa_patch(const sa_app *a,unsigned track){
    if(a->g.type==SO_SONG)return &a->g.song.patch[track];
    if(a->page==SA_REC&&ru_active(&a->ru)&&a->recorder.cfg.back_song)return &a->recorder.back_song.patch[track];
    return &a->standalone_patch[track];
}
static unsigned sa_selected_track(const sa_app *a){
    return a->page==SA_REC?a->ru.cfg.track:a->g.type==SO_SONG?a->g.song.track:a->monitor;
}
static const uint8_t sa_sel_pages[3]={SA_INST,SA_OSC,SA_FILTER};
static int sa_on_sel(const sa_app *a){return a->page==SA_INST||a->page==SA_OSC||a->page==SA_FILTER;}
static unsigned sa_sel_index(const sa_app *a){return a->page==SA_OSC?1u:a->page==SA_FILTER?2u:0u;}
static void sa_sel_set(sa_app *a,unsigned page){a->sel_page=(uint8_t)page;a->page=sa_sel_pages[page];}
static int sa_patch_modified(const sa_app *a,unsigned track){
    sm_track t=sa_track(a,track);st_patch ref;
    st_default(&ref,track,t.preset);
    return memcmp(&ref,sa_patch(a,track),sizeof ref)!=0;
}
static const uint8_t sa_param_page[5][4]={{0,1,2,3},{4,5,6,255},{7,8,9,10},{11,12,13,255},{14,15,16,17}};
static const char *const sa_param_names[ST_PATCH_N]={"WAVE","DETUNE","OSC MIX","NOISE","CUTOFF","RES","INTERVAL","ATK","DEC","SUS","REL","RATE","PITCH","FILTER","DIST","CHORUS","DELAY","REVERB"};
static void sa_remember(sa_app *a){
    if(a->g.type==SO_MOTIF)a->last_motif=a->g.m.id;
    if(a->g.type==SO_SONG)a->last_song=a->g.song.id;
}
static void sa_stop(sa_app *a){
    if(a->song_cancel)a->song_cancel();
    a->transport_serial++;sp_stop(&a->player);a->loop=0;a->song_remaining=a->song_infinite=a->motif_pending=0;a->g.song.playing=a->g.song.audition=0;a->ru.preview=0;
}
static int sa_refs(void *v,unsigned t,uint16_t i,sm_ref *r){
    sa_app *a=v;unsigned k=a->ref_base[t]+i;
    if(k>=a->g.song.n||a->g.song.occ[k].track!=t)return SS_BAD;
    r->bar=a->g.song.occ[k].bar;r->id=a->g.song.occ[k].id;return SS_OK;
}
static int sa_song_play(sa_app *a,int from_zero){
    sm_song m={0};unsigned t,i=0;se_song *e=&a->g.song;int rc;
    sa_stop(a);m.bpm=e->bpm;m.play_count=e->play_count;
    for(t=0;t<6;t++){m.t[t]=e->t[t];m.patch[t]=e->patch[t];m.t[t].count=0;a->ref_base[t]=(uint16_t)i;
        while(i<e->n&&e->occ[i].track==t){m.t[t].count++;i++;}}
    if(i!=e->n)return SS_BAD;
    a->song_start=from_zero?0:e->start;
    a->song_display_tick=(uint32_t)a->song_start*SM_BAR;a->song_display_pass=1;
    rc=a->song_begin?a->song_begin(&a->player,a->s,&m,a->song_start,e->length,sa_refs,a):
        sp_start_source(&a->player,a->s,&m,a->song_start,e->length,6,a->sink,a->ctx,sa_refs,a);
    if(!rc){e->playing=1;a->song_infinite=e->play_count==SM_PLAY_LOOP;
        a->song_remaining=e->play_count>=2?e->play_count:1;}
    return rc;
}
static int sa_read_preview(sa_app *a,uint16_t id){
    sm_motif m;sm_iter it;unsigned i;int rc;
    if((rc=sm_mopen(a->s,id,&m)))return rc;
    if(m.count>SA_CAP)return SS_FULL;
    sm_iter_init(&it,&m);
    for(i=0;i<m.count;i++)if((rc=sm_next(a->s,&it,&a->aux.take[i])))return rc;
    a->preview_n=m.count;a->preview_bars=m.bars;a->preview_id=id;return SS_OK;
}
static int sa_loop_start(sa_app *a,unsigned kind){
    const sm_note *n;uint16_t count,bpm=120;uint8_t bars,track=a->monitor;
    int rc;sm_track cfg;
    if(kind==1){count=a->g.m.n;bars=a->g.m.bars;
        /* Keep the current pass immutable, even in the portable emulator. */
        memcpy(a->aux.take,a->g.m.notes,count*sizeof(sm_note));n=a->aux.take;}
    else {
        uint16_t id=kind==2?a->g.song.pending:a->ru.cfg.motif;
        if((rc=sa_read_preview(a,id)))return rc;
        n=a->aux.take;count=a->preview_n;bars=a->preview_bars;
        if(kind==2){track=a->g.song.track;bpm=a->g.song.bpm;}
        else{track=a->ru.cfg.track;bpm=a->ru.cfg.bpm;}
    }
    cfg=sa_track(a,track);
    if(kind==3){cfg.channel=a->ru.cfg.channel;cfg.transpose=a->ru.cfg.transpose;cfg.mute=0;}
    a->transport_serial++;
    rc=sp_start_ram(&a->player,a->s,n,count,bars,track,cfg,bpm,a->ram_sink?a->ram_sink:a->sink,a->ctx);
    if(!rc){a->motif_pending=0;a->loop=(uint8_t)kind;a->g.song.audition=kind==2;a->ru.preview=kind==3;}
    return rc;
}
static const uint8_t sa_glo_pages[3]={SA_MIX,SA_STORAGE,SA_SYSTEM};
static int sa_on_glo(const sa_app *a){return a->page==SA_MIX||a->page==SA_STORAGE||a->page==SA_SYSTEM;}
static int sa_refresh(sa_app *a){
    if(a->page==SA_LIBRARY_M||a->page==SA_LIBRARY_S){
        uint8_t type=a->page==SA_LIBRARY_M?SO_MOTIF:SO_SONG;
        if(a->lib.type==SO_MOTIF||a->lib.type==SO_SONG)
            sl_remember(&a->lib,&a->library_view[a->lib.type==SO_SONG]);
        return sl_restore(&a->lib,a->s,type,&a->library_view[type==SO_SONG]);
    }
    if(a->page==SA_STORAGE)return sl_measure(a->s,&a->stats);
    return SS_OK;
}
static int sa_glo_set(sa_app *a,unsigned page){
    if(sa_locked(a)||page>2)return SS_BUSY;
    a->glo_page=(uint8_t)page;a->page=sa_glo_pages[page];return sa_refresh(a);
}
static int sa_open(sa_app *a,uint8_t type,uint16_t id,int create){
    int rc;sa_remember(a);
    if(sa_locked(a))return SS_BUSY;
    rc=sg_request(&a->g,type,id,create);
    if(!rc){a->page=sa_edit_page(a);sa_remember(a);}
    return rc;
}
static int sa_page_editor(sa_app *a,uint8_t type){
    uint16_t id=type==SO_MOTIF?a->last_motif:a->last_song;so_rec r;int rc;
    if(a->g.type==type){a->page=sa_edit_page(a);return SS_OK;}
    if(id&&so_find(a->s,type,id,&r)==SS_OK)return sa_open(a,type,id,0);
    rc=se_browse(a->s,type,0,1,&id);
    if(rc==SS_MISSING)return sa_open(a,type,0,1);
    return rc?rc:sa_open(a,type,id,0);
}
/* REC entrance has explicit dirty gate before shared buffers are reused. */
static int sa_enter_rec(sa_app *a,int backing){
    uint16_t id=a->g.type==SO_MOTIF?a->g.m.id:a->last_motif;so_rec r;int rc;
    if(sa_locked(a))return SS_BUSY;
    if(sg_dirty(&a->g)){
        a->g.modal=SG_MODAL_DIRTY;a->g.choice=SG_SWITCH_CANCEL;
        a->rec_after=1;a->back_after=(uint8_t)backing;return SS_BUSY;
    }
    if(!id||so_find(a->s,SO_MOTIF,id,&r)!=SS_OK){
        rc=se_browse(a->s,SO_MOTIF,0,1,&id);if(rc)return rc;
    }
    ru_init(&a->ru,a->s,&a->recorder,a->work.notes,a->aux.take,SA_CAP,a->sink,a->ctx);
    a->ru.external_backing=a->song_begin!=0;
    a->ru.cfg.track=a->monitor;a->ru.cfg.channel=a->standalone[a->monitor].channel;a->ru.cfg.transpose=a->standalone[a->monitor].transpose;
    if(backing&&a->g.type==SO_SONG)rc=ru_from_song(&a->ru,&a->g.song,id);
    else rc=ru_motif(&a->ru,id);
    if(rc)return rc;
    sa_remember(a);a->g.type=0;a->g.m.dirty=a->g.song.dirty=0;a->page=SA_REC;
    return SS_OK;
}
static int sa_init(sa_app *a,ss_store *s,sp_sink sink,void *ctx){
    uint16_t id;int rc;unsigned t;
    memset(a,0,sizeof *a);a->s=s;a->sink=sink;a->ctx=ctx;
    for(t=0;t<6;t++){
        a->standalone[t].channel=(uint8_t)(t==5?10:t+1);
        a->standalone[t].preset=(uint8_t)(t==5?0:t);
        a->standalone[t].volume=100;a->standalone[t].pan=64;st_default(&a->standalone_patch[t],t,a->standalone[t].preset);
    }
    sg_init(&a->g,s,a->work.notes,SA_CAP,a->work.occ,SA_CAP,a->aux.bytes,sizeof a->aux.bytes);
    ru_init(&a->ru,s,&a->recorder,a->work.notes,a->aux.take,SA_CAP,sink,ctx);
    while(s->cur.pending){if((rc=sm_delete_step(s)))return rc;}
    rc=se_browse(s,SO_MOTIF,0,1,&id);
    if(rc==SS_MISSING)return sa_open(a,SO_MOTIF,0,1);
    return rc?rc:sa_open(a,SO_MOTIF,id,0);
}
static int sa_knob(sa_app *a,uint8_t k,int32_t d){
    int rc;uint16_t id;
    if(a->g.modal)return sg_modal_knob(&a->g,k,d);
    if(sa_on_glo(a)&&k==SE_SELECT)return sa_glo_set(a,(unsigned)se_clamp((int32_t)a->glo_page+se_clamp(d,-2,2),0,2));
    if(a->page==SA_HOME||a->page==SA_MONITOR||a->page==SA_SYSTEM||a->page==SA_STORAGE)return SS_OK;
    if(a->page==SA_SAVE){
        if(k!=SE_SELECT&&k!=SE_K1)return SS_BAD;
        a->menu_choice=(uint8_t)se_clamp(a->menu_choice+se_clamp(d,-6,6),0,5);return SS_OK;
    }
    if(a->page==SA_LIBRARY_M||a->page==SA_LIBRARY_S)return sl_knob(&a->lib,k,d);
    if(a->page==SA_REC){
        if(a->recorder.state==SR_REVIEW){
            if(k!=SE_SELECT&&k!=SE_K1)return SS_BAD;
            return ru_select_take(&a->ru,d>0?SR_LAST:SR_CURRENT);
        }
        return ru_knob(&a->ru,k,d);
    }
    if(sa_on_sel(a)&&k==SE_SELECT){
        if(sa_locked(a))return SS_BUSY;
        sa_sel_set(a,(unsigned)se_clamp((int32_t)sa_sel_index(a)+se_clamp(d,-2,2),0,2));return SS_OK;
    }
    if(a->page>=SA_OSC&&a->page<=SA_FX){
        unsigned t=sa_selected_track(a),p;st_patch *patch=a->g.type==SO_SONG?&a->g.song.patch[t]:&a->standalone_patch[t];
        if(sa_locked(a))return SS_BUSY;
        if(k==SE_ALGORITHM){if(a->g.type==SO_SONG)se_smove(&a->g.song,0,d);else a->monitor=(uint8_t)se_clamp(a->monitor+se_clamp(d,-6,6),0,5);return SS_OK;}
        if(k<SE_K1||k>SE_K4)return SS_BAD;
        p=sa_param_page[a->page-SA_OSC][k-SE_K1];
        if(p>=ST_PATCH_N||(t==5&&p<14))return SS_BAD;
        {int8_t old=patch->v[p];patch->v[p]=(int8_t)se_clamp(old+se_clamp(d,-127,127),st_lo[p],st_hi[p]);
         if(old!=patch->v[p]&&a->g.type==SO_SONG)a->g.song.dirty=1;}
        return SS_OK;
    }
    if(a->page==SA_INST||a->page==SA_ROUTE){
        uint8_t track=a->g.type==SO_SONG?a->g.song.track:a->monitor;
        sm_track *t=a->g.type==SO_SONG?&a->g.song.t[track]:&a->standalone[track];
        sm_track old_track=*t;
        if(sa_locked(a))return SS_BUSY;
        d=se_clamp(d,-127,127);
        if(k==SE_ALGORITHM){
            if(a->g.type==SO_SONG)se_smove(&a->g.song,0,d);
            else a->monitor=(uint8_t)se_clamp(a->monitor+d,0,5);
            return SS_OK;
        }
        if(a->page==SA_INST){
            if(k==SE_K1||k==SE_PRESET){
                uint8_t old=t->preset;
                t->preset=(uint8_t)se_clamp(t->preset+d,0,track==5?0:ST_PATCH_BANK-1);
                if(old!=t->preset)st_default(a->g.type==SO_SONG?&a->g.song.patch[track]:&a->standalone_patch[track],track,t->preset);
            }
            else if(k==SE_K2)t->volume=(uint8_t)se_clamp(t->volume+d,0,127);
            else if(k==SE_K3)t->pan=(uint8_t)se_clamp(t->pan+d,0,127);
            else if(k==SE_K4)t->mute=(uint8_t)se_clamp(t->mute+d,0,1);
            else return SS_BAD;
        }else{
            if(k==SE_K1)t->channel=(uint8_t)se_clamp(t->channel+d,1,16);
            else if(k==SE_K2)t->transpose=(int8_t)se_clamp(t->transpose+d,track==5?0:-36,track==5?0:36);
            else return SS_BAD;
        }
        if(a->g.type==SO_SONG&&memcmp(&old_track,t,sizeof *t))a->g.song.dirty=1;
        return SS_OK;
    }
    if(a->page==SA_MIX){
        se_song *e=&a->g.song;unsigned song=a->g.type==SO_SONG,track=sa_selected_track(a);
        sm_track *t=song?&e->t[track]:&a->standalone[track],old=*t;
        uint16_t bpm=e->bpm;
        if(sa_locked(a))return SS_BUSY;
        d=se_clamp(d,-300,300);
        if(k==SE_ALGORITHM){if(song)se_smove(e,0,d);else a->monitor=(uint8_t)se_clamp(a->monitor+d,0,5);return SS_OK;}
        if(k==SE_K1){if(!song)return SS_BAD;e->bpm=(uint16_t)se_clamp(e->bpm+d,20,300);}
        else if(k==SE_K2)t->volume=(uint8_t)se_clamp(t->volume+d,0,127);
        else if(k==SE_K3)t->pan=(uint8_t)se_clamp(t->pan+d,0,127);
        else if(k==SE_K4)t->mute=(uint8_t)se_clamp(t->mute+d,0,1);
        else return SS_BAD;
        if(song&&(bpm!=e->bpm||memcmp(&old,t,sizeof old)))e->dirty=1;
        return SS_OK;
    }
    if(a->page==SA_MOTIF){
        if(k==SE_PRESET){
            if(sa_running(a))return SS_BUSY;
            if((rc=se_browse(a->s,SO_MOTIF,a->g.m.id,d,&id)))return rc;
            return sa_open(a,SO_MOTIF,id,0);
        }
        if(sa_running(a)&&k!=SE_SELECT&&k!=SE_ALGORITHM&&!(a->player.running&&a->loop==1))return SS_BUSY;
        {
            int selected=a->g.m.selected<a->g.m.n;
            sm_note old=selected?a->g.m.notes[a->g.m.selected]:(sm_note){0};
            rc=se_mknob(&a->g.m,k,d);
            if(!rc&&a->player.running&&a->loop==1&&selected&&(k==SE_K1||k==SE_K2||k==SE_K4)){
                /* Only publish edits that change an existing note. Empty
                 * cursor defaults and clamped/no-op edits need no rebuild. */
                int changed=a->g.m.selected<a->g.m.n&&memcmp(&old,&a->g.m.notes[a->g.m.selected],sizeof old)!=0;
                if(changed){a->motif_revision++;a->motif_pending=1;}
            }
            return rc;
        }
    }
    if(a->page==SA_SONG){
        int audition=a->g.song.audition;
        rc=se_sknob(&a->g.song,k,d);
        if(!rc&&audition&&(k==SE_PRESET||k==SE_ALGORITHM)){sa_stop(a);rc=sa_loop_start(a,2);}
        return rc;
    }
    return SS_BAD;
}
static int sa_modal(sa_app *a,int plus){
    int rc;uint8_t modal=a->g.modal;
    if(a->rec_after&&modal==SG_MODAL_DIRTY){
        unsigned choice=plus?a->g.choice:SG_SWITCH_CANCEL;int back=a->back_after;
        if(choice==SG_SWITCH_CANCEL){a->g.modal=0;a->rec_after=0;return SS_OK;}
        if(choice==SG_SWITCH_SAVE){if((rc=sg_save(&a->g,0)))return rc;}
        else{
            uint8_t type=a->g.type;uint16_t id=sg_id(&a->g);so_rec r;
            if(type==SO_MOTIF)a->g.m.dirty=0;else a->g.song.dirty=0;
            if(so_find(a->s,type,id,&r)==SS_OK){if((rc=sg_load(&a->g,type,id,0)))return rc;}
            else {a->g.type=0;back=0;}
        }
        a->g.modal=0;a->rec_after=0;return sa_enter_rec(a,back);
    }
    {int cancelled=!plus||(modal==SG_MODAL_DIRTY&&a->g.choice==SG_SWITCH_CANCEL)||(modal==SG_MODAL_DELETE&&a->g.choice!=0);
    rc=sg_modal_button(&a->g,plus);
    if(rc)return rc;
    if(cancelled)return SS_OK;}
    if(modal==SG_MODAL_DELETE&&!a->g.type){
        while(a->s->cur.pending){if((rc=sg_cleanup(&a->g)))return rc;}
        a->page=a->g.delete_type==SO_SONG?SA_LIBRARY_S:SA_LIBRARY_M;return sa_refresh(a);
    }
    if(modal==SG_MODAL_DIRTY||modal==SG_MODAL_NAME){a->page=sa_edit_page(a);sa_remember(a);}
    return SS_OK;
}
static int sa_key(sa_app *a,uint8_t key,int hold){
    int rc;uint8_t type;
    if(a->g.modal){if(key==SA_PLUS||key==SA_MINUS)return sa_modal(a,key==SA_PLUS);return SS_BUSY;}
    if(a->page==SA_REC&&a->recorder.state==SR_REVIEW){
        if(key==SA_PLUS){
            rc=ru_review(&a->ru,RU_ACCEPT,a->ru.empty_confirm,&a->g.m,a->work.notes,SA_CAP);
            if(!rc){a->monitor=a->ru.cfg.track;a->g.type=SO_MOTIF;a->page=SA_MOTIF;sa_remember(a);}return rc;
        }
        if(key==SA_MINUS)return ru_review(&a->ru,RU_CANCEL,1,0,0,0);
        if(key==SA_RETRY||(key==SA_REC_KEY&&hold))return ru_review(&a->ru,RU_RETRY,1,0,0,0);
        return SS_BUSY;
    }
    if(key==SA_GLO&&hold&&a->page!=SA_REC){
        if(a->page==SA_MONITOR)a->page=a->monitor_from;
        else{a->monitor_from=a->page;a->page=SA_MONITOR;}return SS_OK;
    }
    if(a->page==SA_MONITOR){
        if(key==SA_BACK||key==SA_GLO){a->page=a->monitor_from;return SS_OK;}
        if(key!=SA_PLAY)return SS_BUSY;
        a->page=a->monitor_from;
    }
    /* HOME is a non-destructive overview. Keep REC on its own page
     * during capture/preview: native input routing depends on that page. */
    if(key==SA_BACK){
        if(a->page==SA_HOME){a->page=a->home_from;return SS_OK;}
        if(a->page==SA_REC&&ru_locked(&a->ru))return SS_BUSY;
        a->home_from=a->page;a->page=SA_HOME;return SS_OK;
    }
    if(a->page==SA_HOME&&key==SA_PLAY)a->page=a->g.type?sa_edit_page(a):a->home_from;
    if(key==SA_PLAY){
        if(a->page==SA_REC){
            rc=ru_play(&a->ru);
            if(rc==RU_PREVIEW){rc=sa_loop_start(a,3);if(rc)a->ru.preview=0;return rc;}
            if(rc==RU_STOP_PREVIEW){sa_stop(a);return SS_OK;}return rc;
        }
        if(a->page==SA_MOTIF||a->page==SA_SONG){
            if((a->player.running||a->g.song.playing)&&!hold&&!a->g.song.audition){sa_stop(a);return SS_OK;}
            sa_stop(a);
            return a->page==SA_MOTIF?sa_loop_start(a,1):sa_song_play(a,hold);
        }return SS_BAD;
    }
    if(key==SA_REC_KEY&&a->page==SA_REC){if(hold)return ru_page(&a->ru,a->ru.page^1);return ru_arm(&a->ru);}
    if(sa_locked(a)){
        if(key==SA_PLUS&&a->page==SA_SONG&&a->g.song.audition){sa_stop(a);return SS_OK;}
        return SS_BUSY;
    }
    if(key==SA_EDIT||key==SA_SEQ){
        type=key==SA_EDIT?SO_MOTIF:SO_SONG;
        if(hold||a->page==(key==SA_EDIT?SA_MOTIF:SA_SONG)){
            a->page=key==SA_EDIT?SA_LIBRARY_M:SA_LIBRARY_S;return sa_refresh(a);
        }
        return sa_page_editor(a,type);
    }
    if(key==SA_REC_KEY)return sa_enter_rec(a,hold&&a->g.type==SO_SONG);
    if(key==SA_SEL){sa_sel_set(a,hold?0u:sa_on_sel(a)?(sa_sel_index(a)+1u)%3u:a->sel_page);return SS_OK;}
    if(key==SA_ENV_KEY){a->page=SA_ENV;return SS_OK;}
    if(key==SA_LFO_KEY){a->page=SA_LFO;return SS_OK;}
    if(key==SA_FX_KEY){a->page=SA_FX;return SS_OK;}
    if(key==SA_ROUTING){a->page=SA_ROUTE;return SS_OK;}
    if(key==SA_GLO)return sa_glo_set(a,sa_on_glo(a)?(a->glo_page+1u)%3u:a->glo_page);
    if(key==SA_SAVE_KEY){
        if(!a->g.type)return SS_MISSING;
        if(a->page==SA_SAVE){a->page=a->menu_from;return SS_OK;}
        a->menu_from=a->page;a->menu_choice=SG_SAVE;a->page=SA_SAVE;return SS_OK;
    }
    if(a->page==SA_SAVE&&(key==SA_PLUS||key==SA_MINUS)){
        if(key==SA_MINUS||a->menu_choice==SG_CANCEL){a->page=a->menu_from;return SS_OK;}
        rc=sg_action(&a->g,a->menu_choice);
        if(!rc&&!a->g.modal){a->page=sa_edit_page(a);sa_remember(a);}return rc;
    }
    if(a->page==SA_LIBRARY_M||a->page==SA_LIBRARY_S){
        if(key==SA_PLUS){
            if(!hold&&!a->lib.selected)return SS_MISSING;
            return sa_open(a,a->lib.type,a->lib.selected,hold);
        }
        if(key==SA_MINUS)return sa_page_editor(a,a->lib.type);
        return SS_BAD;
    }
    if(a->page==SA_MOTIF){
        if(key==SA_PLUS)return se_minsert(&a->g.m);
        if(key==SA_MINUS)return hold?sg_clear_begin(&a->g):se_mdelete(&a->g.m);
        if(key==SA_CYCLE){se_cycle(&a->g.m);return SS_OK;}
    }
    if(a->page==SA_SONG){
        if(key==SA_PLUS)return hold?sa_loop_start(a,2):se_sinsert(&a->g.song);
        if(key==SA_MINUS)return hold?sg_clear_begin(&a->g):se_sdelete(&a->g.song);
    }
    return SS_BAD;
}
static int sa_elapsed(sa_app *a,uint32_t us){
    int rc;uint32_t ticks=0,rate;
    if(us>1000000u)return SS_BAD;
    if(ru_active(&a->ru))return ru_elapsed(&a->ru,us);
    if(!a->player.running)return SS_OK;
    rate=(uint32_t)a->player.song.bpm*480u;
    while(us){uint32_t k=us>10000?10000:us,n=k*rate+a->player.frac;
        ticks+=n/60000000u;a->player.frac=n%60000000u;us-=k;}
    while(a->player.running){
        uint32_t rem=a->player.end-a->player.tick,frac=a->player.frac;
        uint8_t loop=a->loop;
        if(ticks<rem)return sp_advance(&a->player,a->player.tick+ticks);
        rc=sp_advance(&a->player,a->player.end);if(rc){sa_stop(a);return rc;}
        ticks-=rem;
        if(!loop){
            if(a->g.song.playing&&(a->song_infinite||a->song_remaining>1)){
                sm_song m=a->player.song;
                if(!a->song_infinite)a->song_remaining--;
                a->song_display_pass++;
                rc=sp_start_source(&a->player,a->s,&m,a->song_start,a->g.song.length,6,a->sink,a->ctx,sa_refs,a);
                if(rc){sa_stop(a);return rc;}
            }else{sa_stop(a);return SS_OK;}
        }else if((rc=sa_loop_start(a,loop))){sa_stop(a);return rc;}
        a->player.frac=frac;if(!ticks)break;
    }return SS_OK;
}
static int sa_input(sa_app *a,uint16_t source,uint8_t ch,uint8_t pitch,uint8_t vel){
    if(!ru_active(&a->ru))return SS_OK;
    return ru_input(&a->ru,a->recorder.tick,source,ch,pitch,vel);
}
static void sa_instrument_header(const sa_app *a,const se_canvas *c,const char *title,unsigned track){
    sm_track t=sa_track(a,track);
    const char *context=a->g.type==SO_SONG?(track==5?"SONG DRUM":"SONG ANALOG"):(track==5?"MOTIF DRUM":"MOTIF ANALOG");
    sd_header(c,title,sg_id(&a->g),context,sg_dirty(&a->g));
    sd_text(c,4,22,track==5?"STUDIO KIT":st_names[t.preset<ST_PATCH_BANK?t.preset:0],SD_TEXT);
    if(sa_patch_modified(a,track))sd_text(c,108,22,"*",SD_ACC);
    for(unsigned i=0;i<6;i++){
        int x=124+(int)i*19;char n[3]={'T',(char)('1'+i),0};sm_track m=sa_track(a,i);
        sd_rect(c,x,19,18,13,i==track?SD_ACC:SD_GRID);
        sd_text(c,x+3,22,n,i==track?SD_BG:m.mute?SD_DIM:SD_TEXT);
        if(m.mute)sd_rect(c,x+2,30,14,1,i==track?SD_BG:SD_DIM);
    }
}
static unsigned sa_voice_total(const sa_app *a){
    unsigned n=0;for(unsigned t=0;t<6;t++)n+=a->monitor_voices[t];return n;
}
static uint32_t sa_audible_tick(const sa_app *a){
    return a->g.type==SO_SONG&&a->g.song.playing&&a->song_begin?a->song_display_tick:a->player.tick;
}
static void sa_home_draw(const sa_app *a,const se_canvas *c){
    unsigned t=sa_selected_track(a);int running=sa_running(a);
    const char *name=a->g.type==SO_SONG?a->g.song.name:a->g.type==SO_MOTIF?a->g.m.name:a->ru.name;
    sd_header(c,"HOME",sg_id(&a->g),"STUDIO",sg_dirty(&a->g));
    sd_text(c,4,22,a->g.type==SO_SONG?"SONG":a->g.type==SO_MOTIF?"MOTIF":"REC TARGET",SD_ACC);
    sd_short(c,78,22,name,24,SD_WHITE);
    sd_text(c,4,38,running?"PLAYING":"STOPPED",running?SD_ACC:SD_DIM);
    if(running)sd_label(c,90,38,"BAR ",sa_audible_tick(a)/SM_BAR+1u,SD_HEAD);
    sd_label(c,174,38,"CPU ",a->monitor_cpu,SD_TEXT);
    sd_rect(c,4,52,232,1,SD_GRID);
    for(unsigned i=0;i<6;i++){
        sm_track m=sa_track(a,i);int y=58+(int)i*23;
        uint16_t ink=m.mute?SD_DIM:SD_TEXT;
        sd_rect(c,4,y,232,20,i==t?SD_GRID:SD_BG);
        sd_label(c,8,y+6,"T",i+1,i==t?SD_ACC:ink);
        sd_short(c,34,y+6,i==5?"STUDIO KIT":st_names[m.preset<ST_PATCH_BANK?m.preset:0],12,ink);
        sd_rect(c,118,y+7,74,7,SD_GRID);
        if(m.volume&&!m.mute)sd_rect(c,118,y+7,(int)(m.volume*74u/127u),7,SD_ACC);
        sd_label(c,202,y+6,"",a->monitor_voices[i],ink);
        if(m.mute)sd_text(c,220,y+6,"M",SD_DIM);
    }
    sd_label(c,4,201,"VOX ",sa_voice_total(a),SD_TEXT);
    sd_label(c,78,201,"CORES ",a->monitor_cores,SD_TEXT);
    sd_label(c,160,201,"STEALS ",a->monitor_steals,SD_DIM);
    sd_footer(c,"HOME BACK / EDIT MOTIF / SEQ SONG");
}
static void sa_system_draw(const sa_app *a,const se_canvas *c){
    sd_header(c,"GLO 3/3",0,"SYSTEM",0);
    sd_text(c,4,23,"MASHINA STUDIO",SD_ACC);
    sd_text(c,4,38,a->version?a->version:"HOST / EMULATOR",SD_TEXT);
    sd_rect(c,4,54,232,1,SD_GRID);
    sd_label(c,4,64,"CPU LOAD % ",a->monitor_cpu,SD_TEXT);
    sd_label(c,4,82,"ACTIVE CORES ",a->monitor_cores,SD_TEXT);
    sd_text(c,4,100,"AUDIO 22.05 KHZ / STEREO OUT",SD_TEXT);
    sd_text(c,4,118,"MIDI IN: USB / TRS / KEYS",SD_TEXT);
    sd_text(c,4,136,"BLUETOOTH: NOT ENABLED",SD_DIM);
    sd_text(c,4,154,"MIDI OUT: NOT ENABLED",SD_DIM);
    sd_label(c,4,172,"TIMING ERRORS ",a->monitor_faults,SD_TEXT);
    sd_text(c,4,190,"HOLD HOME: PANIC",SD_ACC);
    sd_text(c,4,204,"HOLD BOTH OCT: UBOOT",SD_DIM);
    sd_footer(c,"SELECT PAGE / HOLD GLO MONITOR");
}
static void sa_draw(const sa_app *a,const se_canvas *c){
    if(a->g.modal){sd_modal(c,&a->g);return;}
    if(a->page==SA_REC&&a->recorder.state==SR_REVIEW){sd_review(c,&a->ru);return;}
    switch(a->page){
    case SA_HOME:sa_home_draw(a,c);break;
    case SA_SYSTEM:sa_system_draw(a,c);break;
    case SA_MOTIF:sd_motif_view(c,&a->g.m,a->loop==1&&a->player.running?a->player.tick:SP_INF,a->monitor,a->motif_pending);break;
    case SA_SONG:sd_song_view(c,&a->g.song,a->g.song.playing?(a->song_begin?a->song_display_tick:a->player.tick):SP_INF,a->song_display_pass);break;
    case SA_MONITOR:{
        unsigned i,total=0;uint32_t tick=0,pass=1;unsigned bpm=120;
        if(sa_running(a)){
            bpm=a->player.song.bpm;
            tick=sa_audible_tick(a);
            pass=a->g.type==SO_SONG&&a->g.song.playing?a->song_display_pass:1;
        }else if(a->g.type==SO_SONG)bpm=a->g.song.bpm;
        sd_header(c,"MONITOR",sg_id(&a->g),sa_running(a)?"PLAYING":"LIVE INPUT",sg_dirty(&a->g));
        sd_label(c,4,22,"BPM ",bpm,SD_ACC);
        if(sa_running(a)){sd_label(c,82,22,"BAR ",tick/SM_BAR+1u,SD_TEXT);
            sd_label(c,182,22,"B ",(tick%SM_BAR)/480u+1u,SD_TEXT);}
        else sd_text(c,82,22,"PLAYHEAD IDLE",SD_DIM);
        sd_label(c,4,38,"PASS ",sa_running(a)?pass:0,SD_TEXT);sd_label(c,88,38,"CPU % ",a->monitor_cpu,SD_TEXT);
        sd_label(c,174,38,"CORE ",a->monitor_cores,SD_TEXT);
        sd_rect(c,4,49,232,4,SD_GRID);
        if(a->monitor_cpu)sd_rect(c,4,49,(int)(a->monitor_cpu>100?232:a->monitor_cpu*232u/100u),4,a->monitor_cpu>=90?SD_BLOCKED:SD_ACC);
        for(i=0;i<6;i++){int y=58+(int)i*19;unsigned v=a->monitor_voices[i];total+=v;
            sm_track m=sa_track(a,i);
            sd_label(c,4,y,"T",i+1u,i==sa_selected_track(a)?SD_ACC:SD_TEXT);
            sd_rect(c,34,y,154,12,SD_GRID);
            if(v)sd_rect(c,34,y,(int)(v>16?154:v*154u/16u),12,m.mute?SD_DIM:SD_ACC);
            sd_label(c,198,y,"",v,SD_TEXT);}
        sd_label(c,4,177,"VOICES ",total,SD_TEXT);sd_label(c,126,177,"STEALS ",a->monitor_steals,SD_TEXT);
        sd_label(c,4,193,"LATE ",a->monitor_late,SD_DIM);sd_label(c,126,193,"Q ",a->monitor_queued,SD_DIM);
        sd_label(c,4,209,"TIMING ERRORS ",a->monitor_faults,SD_DIM);
        sd_footer(c,"GLO/HOME BACK   PLAY STOP");break;}
    case SA_REC:sd_rec(c,&a->ru);break;
    case SA_LIBRARY_M:case SA_LIBRARY_S:sd_library_view(c,&a->lib,a->g.type==a->lib.type?sg_id(&a->g):0);break;
    case SA_STORAGE:sd_storage(c,&a->stats);break;
    case SA_SAVE:sd_menu(c,&a->g,a->menu_choice);break;
    case SA_OSC:case SA_FILTER:case SA_ENV:case SA_LFO:case SA_FX:{
        static const char *const titles[]={"OSC 2/3","FLT 3/3","ENV","LFO","FX"};
        static const char *const waves[]={"SAW","SQR","TRI","SIN","PWM"};
        unsigned t=sa_selected_track(a),page=a->page-SA_OSC,i;const st_patch *p=sa_patch(a,t);char b[16];
        sa_instrument_header(a,c,titles[page],t);
        for(i=0;i<4;i++){
            unsigned n=sa_param_page[page][i];int v;
            if(n>=ST_PATCH_N||(t==5&&n<14)){sd_vbar(c,i,"- ",0,0,0,"-");continue;}
            v=p->v[n];
            if(!n){sd_vbar(c,i,sa_param_names[n],v,st_lo[n],st_hi[n],waves[v]);continue;}
            if(st_lo[n]<0)sd_signed(b,v);else sd_num(b,(unsigned)v);
            sd_vbar(c,i,sa_param_names[n],v,st_lo[n],st_hi[n],b);
        }
        sd_footer(c,sa_on_sel(a)?"SELECT PAGE / ALGORITHM TRACK":"ALGORITHM TRACK / HOME BACK");break;}
    case SA_INST:case SA_ROUTE:{
        uint8_t track=a->g.type==SO_SONG?a->g.song.track:a->monitor;
        sm_track t=sa_track(a,track);char b[16];unsigned preset=t.preset<ST_PATCH_BANK?t.preset:0;
        sa_instrument_header(a,c,a->page==SA_INST?"SEL 1/3":"ROUTING",track);
        if(a->page==SA_INST){
            sd_num(b,preset+1);sd_vbar(c,0,"PRESET",preset,0,track==5?0:ST_PATCH_BANK-1,track==5?"KIT":b);
            sd_num(b,t.volume);sd_vbar(c,1,"VOLUME",t.volume,0,127,b);
            sd_pan(b,t.pan);sd_vbar(c,2,"PAN",(int)t.pan-64,-64,63,b);
            sd_vbar(c,3,"MUTE",t.mute,0,1,t.mute?"ON":"OFF");
        }else{
            sd_num(b,t.channel);sd_vbar(c,0,"MIDI CH",t.channel,1,16,b);
            sd_signed(b,t.transpose);sd_vbar(c,1,"TRANSPOSE",t.transpose,track==5?0:-36,track==5?0:36,b);
            sd_vbar(c,2,"ENGINE",0,0,0,track==5?"DRUM":"ANALOG");sd_vbar(c,3,"-",0,0,0,"-");
        }
        sd_footer(c,a->page==SA_INST?"SELECT PAGE / ALGORITHM TRACK":"ALGORITHM TRACK / HOME BACK");break;}
    case SA_MIX:{char b[16];unsigned track=sa_selected_track(a),song=a->g.type==SO_SONG;
        sm_track t=sa_track(a,track);
        sa_instrument_header(a,c,"MIX 1/3",track);
        sd_num(b,song?a->g.song.bpm:120);sd_vbar(c,0,"BPM",song?a->g.song.bpm:120,song?20:0,song?300:0,b);
        sd_num(b,t.volume);sd_vbar(c,1,"VOLUME",t.volume,0,127,b);
        sd_pan(b,t.pan);sd_vbar(c,2,"PAN",(int)t.pan-64,-64,63,b);
        sd_vbar(c,3,"MUTE",t.mute,0,1,t.mute?"ON":"OFF");
        sd_footer(c,"SELECT PAGE / ALGORITHM TRACK");break;}
    }
}
#endif
