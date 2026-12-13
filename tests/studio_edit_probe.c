#define main studio_core_old_main
#include "studio_core_probe.c"
#undef main
#include "../studio/edit_draw.h"
static se_motif me;
static se_song se;
static sm_note nb[256];
static se_occ ob[512];
static unsigned boxes,labels;
static uint16_t pix[240*240];
static void rect(void *ctx,int x,int y,int w,int h,uint16_t c){
    (void)ctx;assert(x>=0&&y>=0&&w>0&&h>0&&x+w<=240&&y+h<=240);
    for(int j=y;j<y+h;j++)for(int i=x;i<x+w;i++)pix[j*240+i]=c;
    boxes++;
}
static void label(void *ctx,int x,int y,const char *s,uint16_t c){
    (void)ctx;(void)c;assert(x>=0&&y>=0&&y+7<=240&&x+6*(int)strlen(s)<=240);
    labels++;
}
static se_canvas canvas={0,rect,label};
static void mtest(void){
    sm_note ns[]={{0,120,60,100},{1800,480,72,80},{2040,120,10,90},{4000,240,64,99}};
    sm_motif m;unsigned i;
    fresh();motif(1,4,ns,4);
    memset(&me,0,sizeof me);assert(se_mload(&me,&store,1,nb,256)==0);
    assert(me.selected==0&&me.pitch==60);
    assert(se_mparam(&me,2,88)==0&&me.notes[0].vel==88);
    assert(se_mparam(&me,1,240)==0&&me.notes[0].dur==240);
    assert(se_mparam(&me,4,10)==0&&me.notes[0].start==10);
    se_mmove(&me,2,0);assert(me.tick==240&&me.selected!=SE_NO);
    se_mmove(&me,1,0);assert(me.selected==SE_NO);
    assert(se_minsert(&me)==0&&me.n==5&&me.tick==360);
    se_mmove(&me,0,4);assert(se_minsert(&me)==0&&me.n==6&&me.tick==360);
    assert(se_mdelete(&me)==0&&me.n==5);
    assert(se_mload(&me,&store,1,nb,256)==SS_BUSY);
    se_mmove(&me,0,127);assert(me.pitch==127&&me.low==112);
    se_mmove(&me,0,-127);assert(me.pitch==0&&me.low==0);
    se_mmove(&me,14,60);assert(me.view==1920);
    assert(se_mclear(&me,0,0)==SS_BUSY&&me.n==5);
    assert(se_mclear(&me,0,1)==0&&me.n==3);
    for(i=0;i<me.n;i++)assert(me.notes[i].start<1800||me.notes[i].start>=3840);
    assert(se_mgrid(&me,80)==0&&me.grid==80);
    sd_motif(&canvas,&me,me.tick,0);sd_motif(&canvas,&me,0xffffffffu,1);
    assert(se_msave(&me,2,data,sizeof data)==0&&!me.dirty);
    assert(sm_mopen(&store,1,&m)==0&&m.count==4);
    assert(sm_mopen(&store,2,&m)==0&&m.count==3);
    assert(se_mknob(&me,SE_PRESET,-1)==0&&me.id==1);
    assert(se_mknob(&me,SE_K4,-20)==0&&me.notes[0].start==0);
    assert(se_mknob(&me,SE_K4,121)==0&&me.notes[0].start==121&&me.tick==120);
    assert(se_mknob(&me,SE_K4,-2)==0&&me.notes[0].start==119&&me.tick==0);
    assert(se_mknob(&me,SE_PRESET,1)==SS_BUSY&&me.id==1);
    me.dirty=0;assert(se_mknob(&me,SE_PRESET,1)==0&&me.id==2);
    assert(se_mclear(&me,1,1)==0&&me.n==0);
    assert(se_msave(&me,2,data,sizeof data)==0);
    assert(sm_mopen(&store,2,&m)==0&&m.count==0&&m.bars==4);
    printf("MOTIF cursor, pitch scroll, grid, duration/velocity/offset, chord insert, all-pitch clear, dirty guard and SAVE AS NEW passed\n");
}
static void motif_render(void){
    sm_note n[]={{0,240,60,127},{1919,120,61,75},{2050,1,127,1}};
    fresh();motif(1,2,n,3);
    memset(&me,0,sizeof me);assert(se_mload(&me,&store,1,nb,256)==SS_OK);
    sd_motif_view(&canvas,&me,120,0,1);
    /* The playhead is visible even over a selected, sustaining note. */
    assert(pix[(SD_MY+(me.low+15-60)*SD_MRH+3)*240+SD_MX+SD_MCW]==SD_HEAD);
    assert(pix[(SD_MY+(me.low+15-60)*SD_MRH+3)*240+2]==SD_ACC);
    /* Quarter/beat lines inside triplet cells, and a partial final cell. */
    assert(se_mgrid(&me,320)==SS_OK);sd_motif_view(&canvas,&me,480,0,0);
    assert(pix[(SD_MY+1)*240+SD_MX+480*SD_MCW/320]==SD_HEAD);
    assert(se_mgrid(&me,80)==SS_OK);se_mmove(&me,1000,127);
    sd_motif_view(&canvas,&me,SP_INF,5,0);
    se_mmove(&me,-1000,-127);sd_motif_view(&canvas,&me,SP_INF,5,0);
    assert(!me.dirty&&me.n==3&&!memcmp(me.notes,n,sizeof n));
    /* Max motif length and one-tick notes also stay inside the canvas. */
    memset(&me,0,sizeof me);assert(se_mload(&me,&store,1,nb,256)==SS_OK);
    me.bars=32;me.grid=40;se_mmove(&me,32767,127);
    sd_motif_view(&canvas,&me,61439,5,0);
    puts("MOTIF beat/loop guides, distinct cursor and playhead, drum labels, edge pitches and read-only render passed");
}
static void stest(void){
    sm_note n={0,120,60,100};uint32_t len;sm_song s;uint16_t bars;
    fresh();motif(1,4,&n,1);motif(2,8,&n,1);
    len=song_payload(big,0,1);assert(sm_save_song(&store,1,big,len)==0);
    memset(&se,0,sizeof se);assert(se_sload(&se,&store,1,ob,512)==0);
    assert(se.length==0&&se_play(&se,0)==SS_MISSING);
    assert(se_sknob(&se,SE_PRESET,1)==0&&se.pending==1&&se.pending_name[0]);
    assert(se_octplus(&se,0)==0&&se.bar==4&&se.length==4);
    assert(se_octplus(&se,0)==0&&se.bar==8&&se.length==8);
    se_smove(&se,-2,0);assert(se_occ_at(&se)!=SE_NO);
    assert(se_sinsert(&se)==SS_BUSY&&se.n==2);
    assert(se_sdelete(&se)==0&&se.length==4&&se.bar==6&&se.pending==1);
    assert(se_pending(&se,2)==0);assert(se_sinsert(&se)==0&&se.bar==14&&se.length==14);
    se_smove(&se,-5,1);assert(se.track==1&&se.bar==9&&se.view==8);
    assert(se_pending(&se,1)==0&&se_sinsert(&se)==0&&se.length==14);
    assert(se_sknob(&se,SE_K1,3)==0);assert(se.start==3&&se.bar==13);
    assert(se_octplus(&se,1)==SE_ACT_AUDITION&&se.audition);
    assert(se_sdelete(&se)==SS_BUSY);assert(se_pending(&se,2)==0);
    se_smove(&se,0,1);assert(se.track==2&&se.pending==2);
    assert(se_octplus(&se,0)==SE_ACT_STOP_AUDITION&&se.n==3);
    assert(se_play(&se,0)==SE_ACT_PLAY&&se.playing&&se.start==3);
    se_smove(&se,-2,-2);assert(se.bar==11&&se.track==0&&se.start==3);
    assert(se_play(&se,1)==SE_ACT_RESTART&&se.start==3);
    assert(se_play(&se,0)==SE_ACT_STOP&&!se.playing);
    sd_song(&canvas,&se,10);
    assert(se_sclear(&se,0,0)==SS_BUSY);
    assert(se_sclear(&se,0,1)==0&&se.n==2&&se.length==13);
    assert(se.pending==2&&se.start==3);
    se.patch[0].v[4]=37;se.patch[1].v[12]=-24;se.patch[5].v[14]=53;se.dirty=1;
    assert(se_ssave(&se,2,data,sizeof data)==0);
    assert(ss_open(&store,io(&flash))==0);
    assert(sm_sopen(&store,2,&s)==0&&s.patch[0].v[4]==37&&s.patch[1].v[12]==-24&&s.patch[5].v[14]==53);
    assert(sm_sopen(&store,1,&s)==0&&s.patch[0].v[4]==st_bank[0].v[4]);
    assert(se_sload(&se,&store,2,ob,512)==0);
    assert(se.patch[0].v[4]==37&&se.patch[1].v[12]==-24);
    assert(sm_sopen(&store,1,&s)==0&&sm_validate_song(&store,&s,&bars)==0&&bars==0);
    assert(sm_sopen(&store,2,&s)==0&&sm_validate_song(&store,&s,&bars)==0&&bars==13);
    se_smove(&se,0,1);assert(se_sclear(&se,1,1)==0&&se.length==4);
    assert(se_ssave(&se,2,data,sizeof data)==0);
    assert(sm_sopen(&store,2,&s)==0&&sm_validate_song(&store,&s,&bars)==0&&bars==4);
    assert(sm_sopen(&store,2,&s)==0&&s.patch[0].v[4]==37&&s.patch[1].v[12]==-24&&s.patch[5].v[14]==53);
    assert(sm_delete_begin(&store,1)==0);while(store.cur.pending)assert(sm_delete_step(&store)==0);
    assert(sm_compact_song(&store,2,data,sizeof data)==0);
    assert(sm_sopen(&store,2,&s)==0&&s.patch[0].v[4]==37&&s.patch[5].v[14]==53);
    puts("Song sound snapshots persist across reboot, SAVE AS NEW and cascade compaction");
    printf("SONG six-track editor, repeat insertion, overlap guard, spillover clear, audition intents, independent start and save passed\n");
}
static void song_render(void){
    sm_note n={0,120,60,100};uint32_t len;
    fresh();motif(1,4,&n,1);
    len=song_payload(big,0,1);assert(sm_save_song(&store,1,big,len)==0);
    memset(&se,0,sizeof se);assert(se_sload(&se,&store,1,ob,512)==SS_OK);
    assert(se_pending(&se,1)==SS_OK&&se_splace(&se)==SS_OK);
    se.bar=3;assert(se_sinsert(&se)==SS_OK);
    se_smove(&se,-5,0);assert(se.bar==2&&se_splace(&se)==SS_BUSY&&se_occ_at(&se)==SE_NO);
    sd_song_view(&canvas,&se,SP_INF,1);
    assert(pix[(SD_SY+SD_SRH-3)*240+SD_SX+2*SD_SCW+8]==SD_BLOCKED);
    assert(se_sinsert(&se)==SS_BUSY&&se.n==1);
    se_smove(&se,5,0);assert(se_splace(&se)==SS_OK);
    sd_song_view(&canvas,&se,SP_INF,1);
    assert(pix[(SD_SY+SD_SRH-3)*240+SD_SX+7*SD_SCW+8]==SD_ACC);
    /* Audible beat cursor remains above a motif block; no auto-scroll. */
    sd_song_view(&canvas,&se,3*SM_BAR+960,2);
    assert(pix[(SD_SY+8)*240+SD_SX+3*SD_SCW+SD_SCW/2]==SD_HEAD);
    assert(se.bar==7&&se.n==1);
    /* Max bar number, five-digit IDs, clipped continuation, muted row. */
    se.view=65528;se.bar=65534;se.track=5;se.length=65535;
    se.occ[0]=(se_occ){65527,65535,8,5};se.t[5].mute=1;
    se.pending=65535;se.pending_bars=2;
    assert(se_splace(&se)==SS_BAD);
    sd_song_view(&canvas,&se,SP_INF,1);
    sd_song_view(&canvas,&se,65534u*SM_BAR+1919u,127);
    assert(se.bar==65534&&se.occ[0].id==65535&&se.n==1);
    puts("SONG placement preview, overlap guard, fractional playhead, high IDs, clipped ends and render bounds passed");
}
int main(void){
    mtest();motif_render();stest();song_render();
    assert(boxes>500&&labels>30);
    printf("Knob mapping, fine timing across grid boundaries, dirty-switch guard and 240x240 render bounds passed: %u rectangles, %u labels; editor state %zu/%zu B; buffers caller-owned\n",boxes,labels,sizeof me,sizeof se);
    return 0;
}
