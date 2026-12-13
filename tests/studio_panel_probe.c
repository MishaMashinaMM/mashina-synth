#define main studio_core_old_main
#include "studio_core_probe.c"
#undef main
#include "../studio/app.h"
static sg_manager g;static sl_library lib;static sl_stats stats;
static ru_ui ru;static sr_rec recorder;
static sm_note notes[512],takea[512],takeb[512];
static se_occ occurrences[512];
static uint8_t scratch[8192];
static unsigned rects,texts,panel_events;
static void rect(void *ctx,int x,int y,int w,int h,uint16_t c){
    (void)ctx;(void)c;assert(x>=0&&y>=0&&w>0&&h>0&&x+w<=240&&y+h<=240);rects++;
}
static void label(void *ctx,int x,int y,const char *s,uint16_t c){
    (void)ctx;(void)c;assert(x>=0&&y>=0&&y+7<=240&&x+6*(int)strlen(s)<=240);texts++;
}
static void outs(void *ctx,uint32_t tick,uint8_t t,uint8_t ch,uint8_t p,uint8_t v,uint16_t tok){
    (void)ctx;(void)tick;(void)t;(void)ch;(void)p;(void)v;(void)tok;panel_events++;
}
static se_canvas cv={0,rect,label};
static void fixture(void){
    sm_note n={0,120,60,100};uint32_t len;unsigned i;
    fresh();
    for(i=12;i>0;i--){
        assert(sm_save_motif(&store,(uint16_t)(i*2),i%2?"ALPHA":"BETA",(uint8_t)(i%2?1:4),&n,1,data,sizeof data)==0);
    }
    len=song_payload(big,2,2);assert(sm_save_song(&store,1,big,len)==0);
    len=song_payload(big,1,4);assert(sm_save_song(&store,3,big,len)==0);
}
static void libraries(void){
    uint16_t id;sl_usage u;
    fixture();assert(sl_open(&lib,&store,SO_MOTIF)==0&&lib.total==12&&lib.n==8&&lib.selected==2);
    assert(lib.row[0].uses==12&&lib.row[1].uses==6);
    assert(sl_knob(&lib,SE_K1,1)==0&&lib.n==4&&lib.selected==18);
    assert(sl_knob(&lib,SE_K1,-1)==0&&lib.n==8&&lib.selected==16);
    assert(sl_knob(&lib,SE_PRESET,-1)==0&&lib.selected==14);
    assert(sl_knob(&lib,SE_K2,1)==0&&lib.total==6&&lib.selected==2);
    assert(sl_knob(&lib,SE_K3,1)==0&&lib.total==6);
    assert(sl_knob(&lib,SE_K4,1)==0&&lib.total==1&&lib.selected==2);
    sd_library(&cv,&lib);
    assert(sl_knob(&lib,SE_K4,1)==0&&lib.total==5&&lib.selected==6);
    assert(sl_free_id(&store,SO_MOTIF,&id)==0&&id==1);
    assert(sl_free_id(&store,SO_SONG,&id)==0&&id==2);
    assert(sl_uses(&store,2,&u)==0&&u.songs==1&&u.refs==12);
    assert(sl_measure(&store,&stats)==0&&stats.visible_motifs==12&&stats.heap.songs==2&&stats.notes==12&&stats.refs==18);
    sd_storage(&cv,&stats);
    assert(sl_open(&lib,&store,SO_SONG)==0&&lib.n==2&&lib.row[0].bars==5&&lib.row[0].bpm==120);
    sd_library(&cv,&lib);
    printf("Library ID ordering, paging, filters, usage, free ID and exact storage counts passed\n");
}
static void management(void){
    sm_motif m;sm_song s;uint16_t bars;so_rec r;unsigned steps=0;
    fixture();sg_init(&g,&store,notes,512,occurrences,512,scratch,sizeof scratch);
    assert(sg_request(&g,SO_MOTIF,2,0)==0);
    assert(se_mparam(&g.m,2,80)==0&&sg_dirty(&g));
    assert(sg_request(&g,SO_MOTIF,4,0)==SS_BUSY&&g.modal==SG_MODAL_DIRTY);
    sd_modal(&cv,&g);
    assert(sg_resolve(&g,SG_SWITCH_CANCEL)==0&&g.m.id==2&&g.m.dirty);
    assert(sg_request(&g,SO_MOTIF,4,0)==SS_BUSY);
    assert(sg_resolve(&g,SG_SWITCH_SAVE)==0&&g.m.id==4&&!g.m.dirty);
    assert(sg_request(&g,SO_MOTIF,2,0)==0&&g.m.notes[0].vel==80);
    assert(sg_name_begin(&g,0)==0);sg_name_copy(g.name,"CANCELLED");sd_modal(&cv,&g);
    assert(sg_name_finish(&g,0)==0&&strcmp(g.m.name,"ALPHA")==0);
    assert(sg_name_begin(&g,1)==0);sg_name_copy(g.name,"COPY");assert(sg_name_finish(&g,1)==0&&g.m.id==1);
    assert(sm_mopen(&store,1,&m)==0&&m.count==1&&sm_mopen(&store,2,&m)==0);
    assert(sg_request(&g,SO_SONG,0,1)==0&&g.song.id==2&&g.song.dirty);
    assert(so_find(&store,SO_SONG,2,&r)==SS_MISSING);
    assert(se_pending(&g.song,2)==0&&se_sinsert(&g.song)==0);
    assert(sg_request(&g,SO_MOTIF,4,0)==SS_BUSY&&sg_resolve(&g,SG_SWITCH_DISCARD)==0);
    assert(so_find(&store,SO_SONG,2,&r)==SS_MISSING);
    assert(sg_request(&g,SO_SONG,0,1)==0&&sg_save(&g,0)==0);
    assert(sg_request(&g,SO_MOTIF,2,0)==0);
    assert(sg_delete_begin(&g)==0&&g.affected.songs==1&&g.affected.refs==12);
    sd_menu(&cv,&g,SG_CANCEL);sd_modal(&cv,&g);
    assert(g.choice==1&&sg_modal_button(&g,1)==0&&sm_mopen(&store,2,&m)==0);
    assert(sg_clear_begin(&g)==0&&g.clear_page==1&&g.clear_all==1&&g.choice==2);
    sd_modal(&cv,&g);assert(sg_modal_button(&g,1)==0&&g.m.n==1);
    assert(sg_clear_begin(&g)==0&&sg_modal_knob(&g,SE_SELECT,-2)==0);
    assert(sg_modal_button(&g,1)==0&&g.m.n==0&&g.m.dirty);
    assert(sg_request(&g,SO_MOTIF,4,0)==SS_BUSY&&sg_modal_knob(&g,SE_SELECT,-1)==0);
    assert(sg_modal_button(&g,1)==0&&g.m.id==4);
    assert(sg_request(&g,SO_MOTIF,2,0)==0&&g.m.n==1);
    assert(sg_delete_begin(&g)==0&&sg_modal_knob(&g,SE_SELECT,-1)==0&&sg_modal_button(&g,1)==0&&g.type==0);
    assert(sm_mopen(&store,2,&m)==SS_MISSING);
    assert(sm_sopen(&store,1,&s)==0&&sm_validate_song(&store,&s,&bars)==0&&bars==0);
    while(store.cur.pending){assert(sg_cleanup(&g)==0);assert(++steps<20);}
    assert(sl_measure(&store,&stats)==0&&stats.visible_motifs==12&&stats.heap.songs==3&&stats.refs==6);
    printf("Dirty save/discard/cancel, staged name, SAVE AS NEW, unsaved creation, delete confirmation and cascade passed\n");
}
static void rec_ui(void){
    sm_motif m;se_motif edit={0};se_song song={0};
    fixture();memset(&recorder,0,sizeof recorder);
    ru_init(&ru,&store,&recorder,takea,takeb,512,outs,0);
    assert(ru_motif(&ru,2)==0&&ru.cfg.bars==1);
    assert(ru_play(&ru)==RU_PREVIEW&&ru_play(&ru)==RU_STOP_PREVIEW);
    assert(ru_knob(&ru,SE_K4,1)==0&&ru.cfg.mode==SR_REPLACE);
    assert(ru_knob(&ru,SE_K3,1)==0);
    assert(se_sload(&song,&store,1,occurrences,512)==0);
    se_smove(&song,0,2);assert(ru_from_song(&ru,&song,2)==0&&ru.back_on&&ru.cfg.track==2);
    assert(ru.cfg.back_first==0&&ru.cfg.back_last==1);
    assert(ru_knob(&ru,SE_K3,1)==0&&ru.cfg.back_last==2);
    sd_rec(&cv,&ru);assert(ru.back_bpm==song.bpm);
    assert(ru_knob(&ru,SE_SELECT,-1)==SS_OK&&ru.page==0);sd_rec(&cv,&ru);
    assert(ru_knob(&ru,SE_SELECT,1)==SS_OK&&ru.page==1);
    assert(ru_page(&ru,0)==0&&ru_arm(&ru)==0&&ru_play(&ru)==0&&recorder.state==SR_COUNTIN);
    assert(ru_knob(&ru,SE_K1,1)==SS_BUSY);
    assert(ru_knob(&ru,SE_SELECT,1)==SS_OK&&ru.page==1);sd_rec(&cv,&ru);
    assert(ru_knob(&ru,SE_SELECT,-1)==SS_OK&&ru.page==0);sd_rec(&cv,&ru);
    assert(ru_elapsed(&ru,1000000)==0&&ru_elapsed(&ru,1000000)==0&&recorder.state==SR_RECORD);
    sd_rec(&cv,&ru);
    assert(ru_input(&ru,1930,1,1,65,90)==0&&ru_input(&ru,1970,1,1,65,0)==0);
    assert(sr_advance(&recorder,3840)==0&&recorder.has_last);
    assert(ru_play(&ru)==0&&recorder.state==SR_REVIEW&&ru.choice==SR_LAST);
    sd_review(&cv,&ru);
    assert(ru_select_take(&ru,SR_CURRENT)==0);
    assert(ru_review(&ru,RU_ACCEPT,0,&edit,notes,512)==SS_BUSY&&ru.empty_confirm);
    sd_review(&cv,&ru);
    assert(ru_select_take(&ru,SR_LAST)==0);
    assert(ru_review(&ru,RU_ACCEPT,0,&edit,notes,512)==0&&edit.dirty&&edit.n==1&&edit.notes[0].pitch==65);
    assert(sm_mopen(&store,2,&m)==0&&m.count==1);
    {sm_iter it;sm_note n;sm_iter_init(&it,&m);assert(sm_next(&store,&it,&n)==0&&n.pitch==60);}
    assert(se_msave(&edit,2,scratch,sizeof scratch)==0);
    printf("REC arm/preview, BACKING shortcut and inclusive end, review default, empty confirmation and volatile take acceptance passed\n");
}
/* Match the native lifecycle: the first confirmed format uses NOR
 * callbacks before sa_init has bound the recorder. The old callback's
 * sa_running query dereferenced a NULL ru.r on hardware. */
static sa_app cold_app;
static int cold_ready,cold_unlock;
static int cold_er(void *ctx,uint8_t p){
    if(!cold_unlock||sa_running(&cold_app)||(cold_ready&&sa_locked(&cold_app)))return -1;
    return er(ctx,p);
}
static int cold_pr(void *ctx,uint32_t off,const void *src,uint32_t n){
    if(!cold_unlock||sa_running(&cold_app)||(cold_ready&&sa_locked(&cold_app)))return -1;
    return pr(ctx,off,src,n);
}
static void cold_format(void){
    ss_io native_io={&flash,rd,cold_er,cold_pr};sm_motif m;
    memset(&flash,255,sizeof flash);flash.ops=0;flash.cut=-1;
    memset(&cold_app,0,sizeof cold_app);cold_ready=cold_unlock=0;
    assert(!sa_running(&cold_app)&&!sa_locked(&cold_app)&&!ru_locked(&cold_app.ru));
    assert(ss_open(&store,native_io)==SS_BAD&&flash.ops==0);
    assert(cold_er(&flash,1)==-1&&flash.ops==0);
    cold_unlock=1;
    assert(ss_format(&store,native_io)==SS_OK);
    assert(ss_open(&store,native_io)==SS_OK);
    assert(sa_init(&cold_app,&store,outs,0)==SS_OK);
    cold_ready=1;
    assert(cold_app.g.type==SO_MOTIF&&cold_app.g.m.id==1);
    assert(sa_key(&cold_app,SA_PLUS,0)==SS_OK);
    assert(sa_key(&cold_app,SA_SAVE_KEY,0)==SS_OK);
    assert(sa_key(&cold_app,SA_PLUS,0)==SS_OK);
    assert(sm_mopen(&store,1,&m)==SS_OK&&m.count==1);
    assert(sa_key(&cold_app,SA_PLAY,0)==SS_OK&&sa_running(&cold_app));
    {int before=flash.ops;uint8_t b=255;
     assert(cold_er(&flash,2)==-1&&cold_pr(&flash,2*SS_PAGE,&b,1)==-1&&flash.ops==before);}
    sa_stop(&cold_app);
    assert(ss_open(&store,native_io)==SS_OK);
    memset(&cold_app,0,sizeof cold_app);cold_ready=0;
    assert(sa_init(&cold_app,&store,outs,0)==SS_OK&&cold_app.g.m.n==1);
    puts("Cold native FORMAT before recorder binding, first save/reopen, and playback write lock passed");
}
static void play_modes(void){
    sm_song saved;unsigned count;uint32_t before;
    fixture();assert(sa_init(&cold_app,&store,outs,0)==SS_OK);
    assert(sa_open(&cold_app,SO_MOTIF,2,0)==SS_OK);
    assert(sa_key(&cold_app,SA_PLAY,0)==SS_OK);
    before=cold_app.motif_revision;
    assert(sa_knob(&cold_app,SE_K2,-10)==SS_OK&&cold_app.g.m.notes[0].vel==90&&cold_app.motif_revision==before+1);
    assert(cold_app.player.ram_notes[0].vel==100&&cold_app.motif_pending);
    assert(sa_knob(&cold_app,SE_K1,1)==SS_OK&&sa_knob(&cold_app,SE_K3,1)==SS_OK&&sa_knob(&cold_app,SE_K4,1)==SS_OK);
    assert(sa_elapsed(&cold_app,1000000)==SS_OK&&sa_elapsed(&cold_app,1000000)==SS_OK);
    assert(cold_app.player.ram_notes[0].vel==90&&sa_running(&cold_app)&&!cold_app.motif_pending);
    assert(sa_key(&cold_app,SA_PLAY,0)==SS_OK);
    assert(sg_save(&cold_app.g,0)==SS_OK);
    assert(sa_open(&cold_app,SO_SONG,1,0)==SS_OK);
    assert(cold_app.g.song.play_count==0);
    assert(sa_knob(&cold_app,SE_K2,2)==SS_OK&&sa_knob(&cold_app,SE_K3,1)==SS_OK);
    assert(cold_app.g.song.play_count==3);
    assert(sg_save(&cold_app.g,0)==SS_OK&&sm_sopen(&store,1,&saved)==SS_OK&&saved.play_count==3);
    assert(sa_open(&cold_app,SO_SONG,1,0)==SS_OK&&cold_app.g.song.play_count==3);
    sd_song(&cv,&cold_app.g.song,SP_INF);
    assert(sa_key(&cold_app,SA_PLAY,0)==SS_OK);
    count=cold_app.g.song.length*2u;
    for(unsigned i=0;i<count*3u;i++){
        assert(sa_running(&cold_app)&&sa_elapsed(&cold_app,1000000)==SS_OK);
    }
    assert(!sa_running(&cold_app)&&!cold_app.g.song.playing);
    assert(sa_knob(&cold_app,SE_K2,-1)==SS_OK&&cold_app.g.song.play_count==1);
    assert(sa_key(&cold_app,SA_PLAY,0)==SS_OK);
    for(unsigned i=0;i<count*4u;i++)assert(sa_elapsed(&cold_app,1000000)==SS_OK&&sa_running(&cold_app));
    assert(sa_key(&cold_app,SA_PLAY,0)==SS_OK&&!sa_running(&cold_app));
    assert(sa_knob(&cold_app,SE_K2,-1)==SS_OK&&cold_app.g.song.play_count==0);
    assert(sa_key(&cold_app,SA_PLAY,0)==SS_OK);
    for(unsigned i=0;i<count;i++)assert(sa_elapsed(&cold_app,1000000)==SS_OK);
    assert(!sa_running(&cold_app));
    puts("Live K1-K4 edits, persistent song repeat count, ONCE/LOOP/REPEAT and manual stop passed");
}
static void parameter_pages(void){
    unsigned p,t,i;
    fixture();assert(sa_init(&cold_app,&store,outs,0)==SS_OK);
    assert(sa_open(&cold_app,SO_SONG,1,0)==SS_OK);
    for(t=0;t<6;t++){
        cold_app.g.song.track=(uint8_t)t;
        for(p=SA_INST;p<=SA_FX;p++){cold_app.page=(uint8_t)p;sa_draw(&cold_app,&cv);}
        cold_app.page=SA_MIX;sa_draw(&cold_app,&cv);
        for(i=0;i<ST_PATCH_N;i++){cold_app.g.song.patch[t].v[i]=t==5&&i<14?0:st_hi[i];}
        for(p=SA_OSC;p<=SA_FX;p++){cold_app.page=(uint8_t)p;sa_draw(&cold_app,&cv);}
        for(i=0;i<ST_PATCH_N;i++){cold_app.g.song.patch[t].v[i]=t==5&&i<14?0:st_lo[i];}
        for(p=SA_OSC;p<=SA_FX;p++){cold_app.page=(uint8_t)p;sa_draw(&cold_app,&cv);}
    }
    for(i=0;i<5;i++)sd_battery(&cv,i);
    puts("Vertical parameter columns: all six tracks, endpoints, battery and canvas bounds passed");
}
static void instrument_navigation(void){
    sm_song saved;sm_track t;st_patch patch;
    fixture();assert(sa_init(&cold_app,&store,outs,0)==SS_OK);
    assert(sa_open(&cold_app,SO_SONG,1,0)==SS_OK);
    assert(sa_key(&cold_app,SA_SEL,0)==SS_OK&&cold_app.page==SA_INST);
    assert(sa_key(&cold_app,SA_SEL,0)==SS_OK&&cold_app.page==SA_OSC);
    assert(sa_knob(&cold_app,SE_SELECT,1)==SS_OK&&cold_app.page==SA_FILTER);
    assert(sa_key(&cold_app,SA_ENV_KEY,0)==SS_OK&&cold_app.page==SA_ENV);
    assert(sa_key(&cold_app,SA_SEL,0)==SS_OK&&cold_app.page==SA_FILTER);
    assert(sa_key(&cold_app,SA_SEL,1)==SS_OK&&cold_app.page==SA_INST);
    assert(sa_knob(&cold_app,SE_ALGORITHM,3)==SS_OK&&cold_app.g.song.track==3);
    assert(!cold_app.g.song.dirty);
    assert(sa_knob(&cold_app,SE_K1,1)==SS_OK&&!sa_patch_modified(&cold_app,3));
    t=cold_app.g.song.t[3];
    assert(sa_knob(&cold_app,SE_K2,-12)==SS_OK&&cold_app.g.song.t[3].volume==t.volume-12);
    assert(sa_knob(&cold_app,SE_SELECT,1)==SS_OK&&cold_app.page==SA_OSC);
    assert(sa_knob(&cold_app,SE_K3,1)==SS_OK&&sa_patch_modified(&cold_app,3));
    patch=cold_app.g.song.patch[3];sa_draw(&cold_app,&cv);
    assert(sa_knob(&cold_app,SE_ALGORITHM,2)==SS_OK&&cold_app.g.song.track==5);
    assert(sa_knob(&cold_app,SE_K1,1)==SS_BAD);
    assert(sa_key(&cold_app,SA_SEL,1)==SS_OK&&cold_app.page==SA_INST);
    assert(sa_knob(&cold_app,SE_K4,1)==SS_OK&&cold_app.g.song.t[5].mute);
    sa_draw(&cold_app,&cv);
    assert(sg_save(&cold_app.g,0)==SS_OK&&sm_sopen(&store,1,&saved)==SS_OK);
    assert(!memcmp(&patch,&saved.patch[3],sizeof patch)&&saved.t[5].mute);
    assert(sa_key(&cold_app,SA_SEL,0)==SS_OK&&cold_app.page==SA_OSC);
    assert(sa_knob(&cold_app,SE_ALGORITHM,-2)==SS_OK&&sa_patch_modified(&cold_app,3));
    assert(!cold_app.g.song.dirty);
    puts("SEL page recall, direct page selection, track isolation, edited-preset mark, drum guard and song patch save passed");
}
static void rec_navigation(void){
    fixture();assert(sa_init(&cold_app,&store,outs,0)==SS_OK);
    assert(sa_open(&cold_app,SO_MOTIF,2,0)==SS_OK);
    assert(sa_key(&cold_app,SA_REC_KEY,0)==SS_OK);
    assert(sa_knob(&cold_app,SE_ALGORITHM,2)==SS_OK);
    assert(sa_key(&cold_app,SA_REC_KEY,0)==SS_OK);
    assert(sa_key(&cold_app,SA_PLAY,0)==SS_OK);
    assert(sa_elapsed(&cold_app,100000)==SS_OK);
    assert(sa_key(&cold_app,SA_PLAY,0)==SS_OK&&cold_app.recorder.state==SR_REVIEW);
    sa_draw(&cold_app,&cv);
    assert(sa_key(&cold_app,SA_REC_KEY,0)==SS_BUSY&&cold_app.recorder.state==SR_REVIEW);
    assert(sa_key(&cold_app,SA_REC_KEY,1)==SS_OK&&ru_active(&cold_app.ru));
    assert(sa_elapsed(&cold_app,100000)==SS_OK);
    assert(sa_key(&cold_app,SA_PLAY,0)==SS_OK);
    assert(sa_key(&cold_app,SA_PLUS,0)==SS_OK&&cold_app.page==SA_MOTIF&&cold_app.monitor==2);
    puts("REC page navigation, physical hold-REC retry, and accepted take monitor track passed");
}
static void global_pages(void){
    uint16_t id;uint32_t serial;unsigned volume;
    fixture();assert(sa_init(&cold_app,&store,outs,0)==SS_OK);
    assert(sa_open(&cold_app,SO_MOTIF,2,0)==SS_OK);id=sg_id(&cold_app.g);
    assert(sa_key(&cold_app,SA_BACK,0)==SS_OK&&cold_app.page==SA_HOME);
    sa_draw(&cold_app,&cv);assert(sg_id(&cold_app.g)==id&&!sg_dirty(&cold_app.g));
    assert(sa_key(&cold_app,SA_BACK,0)==SS_OK&&cold_app.page==SA_MOTIF);
    assert(sa_key(&cold_app,SA_GLO,0)==SS_OK&&cold_app.page==SA_MIX);
    assert(sa_knob(&cold_app,SE_K1,1)==SS_BAD);
    volume=cold_app.standalone[0].volume;
    assert(sa_knob(&cold_app,SE_K2,-5)==SS_OK&&cold_app.standalone[0].volume==volume-5&&!sg_dirty(&cold_app.g));
    sa_draw(&cold_app,&cv);
    assert(sa_knob(&cold_app,SE_SELECT,1)==SS_OK&&cold_app.page==SA_STORAGE);
    sa_draw(&cold_app,&cv);
    assert(sa_key(&cold_app,SA_GLO,0)==SS_OK&&cold_app.page==SA_SYSTEM);sa_draw(&cold_app,&cv);
    assert(sa_key(&cold_app,SA_EDIT,0)==SS_OK&&cold_app.page==SA_MOTIF);
    assert(sa_key(&cold_app,SA_GLO,0)==SS_OK&&cold_app.page==SA_SYSTEM);
    assert(sa_key(&cold_app,SA_EDIT,0)==SS_OK&&cold_app.page==SA_MOTIF);
    assert(sa_key(&cold_app,SA_PLAY,0)==SS_OK);serial=cold_app.transport_serial;
    assert(sa_key(&cold_app,SA_BACK,0)==SS_OK&&cold_app.page==SA_HOME&&sa_running(&cold_app));
    assert(sa_key(&cold_app,SA_GLO,1)==SS_OK&&cold_app.page==SA_MONITOR);sa_draw(&cold_app,&cv);
    assert(sa_elapsed(&cold_app,100000)==SS_OK&&cold_app.transport_serial==serial);
    assert(sa_key(&cold_app,SA_GLO,0)==SS_OK&&cold_app.page==SA_HOME);
    assert(sa_key(&cold_app,SA_PLAY,0)==SS_OK&&!sa_running(&cold_app)&&cold_app.page==SA_MOTIF);
    assert(sa_open(&cold_app,SO_SONG,1,0)==SS_OK);
    assert(sa_key(&cold_app,SA_GLO,0)==SS_OK&&cold_app.page==SA_SYSTEM);
    assert(sa_knob(&cold_app,SE_SELECT,-2)==SS_OK&&cold_app.page==SA_MIX);
    assert(sa_knob(&cold_app,SE_K1,1)==SS_OK&&cold_app.g.song.dirty);
    sa_draw(&cold_app,&cv);
    puts("HOME non-destructive overview, GLO recall, standalone mixer, song BPM, monitor during playback and transport stop passed");
}
static void save_library_ui(void){
    uint16_t id;sm_motif m;uint32_t gen;
    fixture();assert(sa_init(&cold_app,&store,outs,0)==SS_OK);
    assert(sa_open(&cold_app,SO_MOTIF,2,0)==SS_OK);
    assert(sa_key(&cold_app,SA_EDIT,0)==SS_OK&&cold_app.page==SA_LIBRARY_M);
    assert(sa_knob(&cold_app,SE_K2,1)==SS_OK&&cold_app.lib.letter==1);
    assert(sa_knob(&cold_app,SE_PRESET,1)==SS_OK);id=cold_app.lib.selected;
    assert(sa_key(&cold_app,SA_SEQ,1)==SS_OK&&cold_app.page==SA_LIBRARY_S);
    assert(sa_key(&cold_app,SA_EDIT,1)==SS_OK&&cold_app.lib.letter==1&&cold_app.lib.selected==id);
    sa_draw(&cold_app,&cv);
    assert(sa_knob(&cold_app,SE_K2,25)==SS_OK&&!cold_app.lib.n);
    gen=store.cur.gen;
    assert(sa_key(&cold_app,SA_PLUS,0)==SS_MISSING&&store.cur.gen==gen);
    assert(sa_key(&cold_app,SA_MINUS,0)==SS_OK&&cold_app.page==SA_MOTIF);
    assert(sa_key(&cold_app,SA_SEL,0)==SS_OK&&cold_app.page==SA_INST);
    assert(sa_key(&cold_app,SA_SAVE_KEY,0)==SS_OK);
    assert(sa_key(&cold_app,SA_MINUS,0)==SS_OK&&cold_app.page==SA_INST);
    assert(sa_key(&cold_app,SA_EDIT,0)==SS_OK&&cold_app.page==SA_MOTIF);
    assert(sa_key(&cold_app,SA_EDIT,0)==SS_OK&&!cold_app.lib.n);
    assert(sa_key(&cold_app,SA_PLUS,1)==SS_OK&&cold_app.page==SA_MOTIF&&sg_dirty(&cold_app.g));
    assert(sa_key(&cold_app,SA_SAVE_KEY,0)==SS_OK);
    assert(sa_key(&cold_app,SA_PLUS,0)==SS_OK&&!sg_dirty(&cold_app.g));
    assert(sm_mopen(&store,sg_id(&cold_app.g),&m)==SS_OK);
    assert(sa_key(&cold_app,SA_SAVE_KEY,0)==SS_OK&&sa_knob(&cold_app,SE_SELECT,1)==SS_OK);
    assert(sa_key(&cold_app,SA_PLUS,0)==SS_OK&&cold_app.g.modal==SG_MODAL_NAME);
    sa_draw(&cold_app,&cv);assert(sa_key(&cold_app,SA_MINUS,0)==SS_OK&&cold_app.page==SA_SAVE);
    assert(sa_key(&cold_app,SA_MINUS,0)==SS_OK&&cold_app.page==SA_MOTIF);
    assert(sa_key(&cold_app,SA_SAVE_KEY,0)==SS_OK&&sa_knob(&cold_app,SE_SELECT,1)==SS_OK);
    assert(sa_key(&cold_app,SA_PLUS,0)==SS_OK);sg_name_copy(cold_app.g.name,"NEW COPY");
    id=sg_id(&cold_app.g);assert(sa_key(&cold_app,SA_PLUS,0)==SS_OK&&sg_id(&cold_app.g)!=id);
    assert(sm_mopen(&store,id,&m)==SS_OK&&sm_mopen(&store,sg_id(&cold_app.g),&m)==SS_OK);
    puts("Separate library recall, explicit new, empty-filter guard, SAVE return, name cancel and copy passed");
}
int main(void){cold_format();save_library_ui();global_pages();rec_navigation();parameter_pages();instrument_navigation();play_modes();libraries();management();rec_ui();assert(rects>50&&texts>50);printf("Panel bounds passed: %u rectangles, %u labels; catalog %zu B, manager %zu B, REC UI %zu B\n",rects,texts,sizeof lib,sizeof g,sizeof ru);return 0;}
