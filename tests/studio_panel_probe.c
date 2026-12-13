#define main studio_core_old_main
#include "studio_core_probe.c"
#undef main
#include "../studio/panel_draw.h"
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
    sd_rec(&cv,&ru);
    assert(ru_page(&ru,0)==0&&ru_arm(&ru)==0&&ru_play(&ru)==0&&recorder.state==SR_COUNTIN);
    assert(ru_knob(&ru,SE_K1,1)==SS_BUSY);
    assert(ru_elapsed(&ru,1000000)==0&&ru_elapsed(&ru,1000000)==0&&recorder.state==SR_RECORD);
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
int main(void){libraries();management();rec_ui();assert(rects>50&&texts>50);printf("Panel bounds passed: %u rectangles, %u labels; catalog %zu B, manager %zu B, REC UI %zu B\n",rects,texts,sizeof lib,sizeof g,sizeof ru);return 0;}
