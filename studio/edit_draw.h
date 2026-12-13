/* 240x240 LCD drawing layer, independent of the existing firmware canvas.
 * Backend supplies clipped rectangle and small (5x7, 6px advance) text.
 * No direct LCD access; UI adapter may use dirty-region/strip rendering.
 */
#ifndef STUDIO_EDIT_DRAW_H
#define STUDIO_EDIT_DRAW_H
#include "edit.h"
#define SD_BG 0x0863u
#define SD_GRID 0x2947u
#define SD_TEXT 0xe73cu
#define SD_DIM 0x8c91u
#define SD_WHITE 0xffffu
#define SD_ACC 0x3652u
#define SD_PLAY 0x23cdu
typedef struct {
    void *ctx;
    void (*rect)(void *,int,int,int,int,uint16_t);
    void (*text)(void *,int,int,const char *,uint16_t);
} se_canvas;
static void sd_rect(const se_canvas *c,int x,int y,int w,int h,uint16_t col){
    if(w>0&&h>0&&x>=0&&y>=0&&x+w<=240&&y+h<=240)c->rect(c->ctx,x,y,w,h,col);
}
static void sd_text(const se_canvas *c,int x,int y,const char *s,uint16_t col){
    char b[41];unsigned n=0;
    if(x<0||x>=240||y<0||y>233)return;
    while(n<40&&s[n]&&x+6*(int)(n+1)<=240){b[n]=s[n];n++;}
    b[n]=0;c->text(c->ctx,x,y,b,col);
}
static void sd_num(char *b,uint32_t n){
    char t[11];unsigned k=0,i=0;
    do{t[k++]=(char)('0'+n%10u);n/=10u;}while(n);
    while(k)b[i++]=t[--k];
    b[i]=0;
}
static void sd_label(const se_canvas *c,int x,int y,const char *prefix,uint32_t n,uint16_t col){
    char b[32];unsigned i=0;
    while(prefix[i]&&i<20){b[i]=prefix[i];i++;}
    sd_num(b+i,n);sd_text(c,x,y,b,col);
}
static void sd_frame(const se_canvas *c,int x,int y,int w,int h,uint16_t col){
    sd_rect(c,x,y,w,1,col);sd_rect(c,x,y+h-1,w,1,col);
    sd_rect(c,x,y,1,h,col);sd_rect(c,x+w-1,y,1,h,col);
}
static void sd_pitch(char *b,unsigned p){
    static const char *const nm[12]={"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"};
    unsigned k=0;const char *s=nm[p%12];int oct=(int)(p/12)-1;
    while(*s)b[k++]=*s++;
    if(oct<0){b[k++]='-';oct=-oct;}
    b[k++]=(char)('0'+oct);b[k]=0;
}
static unsigned sd_black(unsigned p){unsigned k=p%12;return k==1||k==3||k==6||k==8||k==10;}
static uint16_t sd_vel(unsigned v){return (uint16_t)(((2u+v*8u/127u)<<11)|((15u+v*48u/127u)<<5)|(8u+v*23u/127u));}
static void sd_header(const se_canvas *c,const char *kind,uint16_t id,const char *name,int dirty){
    sd_rect(c,0,0,240,240,SD_BG);
    sd_text(c,4,4,kind,SD_ACC);sd_label(c,58,4,"#",id,SD_TEXT);
    /* Reserve battery and dirty marker columns even without native overlay. */
    {char b[17];unsigned n=0;while(n<16&&name[n]){b[n]=name[n];n++;}b[n]=0;sd_text(c,110,4,b,SD_TEXT);}
    if(dirty)sd_text(c,232,4,"*",SD_WHITE);
    sd_rect(c,0,15,240,1,SD_GRID);
}
/* Standard 4-column header reserve: battery 210..229, dirty at 232.
 * Battery uses the measured hardware thresholds, never estimates percent. */
static void sd_battery(const se_canvas *c,unsigned level){
    if(level>4)return;
    sd_rect(c,210,2,20,12,SD_BG);
    sd_frame(c,211,4,16,9,SD_DIM);sd_rect(c,227,6,2,5,SD_DIM);
    for(unsigned k=0;k<3;k++)if(level>k)sd_rect(c,213+4*(int)k,6,3,5,level==4?SD_ACC:SD_TEXT);
    if(level==4){sd_rect(c,218,4,2,3,SD_WHITE);sd_rect(c,216,7,5,1,SD_WHITE);sd_rect(c,217,8,2,3,SD_WHITE);}
}
static void sd_footer(const se_canvas *c,const char *hint){
    sd_rect(c,0,218,240,1,SD_GRID);sd_text(c,4,224,hint,SD_ACC);
}
/* Piano roll: 16 pitches, 16 divisions. Pitch ascends upwards.
 * Distinct layers: bar/beat guides, velocity blocks, white selection,
 * cursor corners, amber audio-clock playhead. No notes or editor state
 * are mutated by drawing. */
#define SD_MX 30
#define SD_MY 36
#define SD_MCW 13
#define SD_MRH 9
#define SD_HEAD 0xfd20u
#define SD_BEAT 0x39c9u
static const char *sd_motif_grid_name(unsigned n){
    switch(n){case 480:return "1/4";case 320:return "1/4T";case 240:return "1/8";
    case 160:return "1/8T";case 120:return "1/16";case 80:return "1/16T";
    case 60:return "1/32";case 40:return "1/32T";default:return "-";}
}
/* Keep labels consistent with the procedural kit's sd_kind mapping. */
static const char *sd_drum_name(unsigned p){
    switch(p){
    case 35:case 36:return "KIK";
    case 38:case 40:return "SNR";
    case 39:return "CLP";
    case 41:case 43:case 45:case 47:case 48:case 50:return "TOM";
    case 42:case 44:return "CHH";
    case 46:return "OHH";
    case 49:case 52:case 55:case 57:return "CRH";
    case 51:case 53:case 59:return "RID";
    default:return "PRC";
    }
}
static void sd_motif_col(const se_canvas *c,unsigned k,const char *label,const char *value){
    unsigned n=0;int x=(int)k*60;
    while(label[n])n++;
    sd_text(c,x+(60-(int)n*6)/2,198,label,SD_DIM);
    n=0;while(value[n])n++;
    sd_text(c,x+(60-(int)n*6)/2,209,value,SD_WHITE);
}
static void sd_motif_view(const se_canvas *c,const se_motif *e,uint32_t play_tick,unsigned track,int pending){
    const int x0=SD_MX,y0=SD_MY,cw=SD_MCW,rh=SD_MRH;
    uint32_t hi=e->view+SE_COLS*e->grid,end=(uint32_t)e->bars*SM_BAR;
    unsigned i,j;char b[16];int drum=track==5;
    const int bottom=y0+SE_ROWS*rh;
    sd_header(c,"MOTIF",e->id,e->name,e->dirty);
    sd_label(c,4,18,"T",track+1,SD_ACC);
    sd_label(c,28,18,"BAR ",e->view/SM_BAR+1,SD_TEXT);
    sd_label(c,94,18,"LEN ",e->bars,SD_DIM);
    if(play_tick!=SP_INF)sd_text(c,154,18,pending?"NEXT LOOP":"PLAY",pending?SD_HEAD:SD_ACC);
    else sd_label(c,154,18,"NOTES ",e->n,SD_DIM);
    for(i=0;i<SE_ROWS;i++){
        unsigned p=e->low+SE_ROWS-1-i;int y=y0+(int)i*rh;
        int selected=p==e->pitch;
        uint16_t key=selected?SD_ACC:drum?SD_GRID:sd_black(p)?0x2104u:0x9cf3u;
        uint16_t ink=selected?SD_BG:drum||sd_black(p)?SD_TEXT:SD_BG;
        sd_rect(c,0,y,29,rh-1,key);
        if(drum)sd_text(c,2,y+1,sd_drum_name(p),ink);
        else{sd_pitch(b,p);sd_text(c,2,y+1,b,ink);}
        for(j=0;j<SE_COLS;j++){
            uint32_t at=e->view+j*e->grid;
            sd_rect(c,x0+(int)j*cw,y,cw-1,rh-1,at>=end?0x0841u:sd_black(p)&&!drum?0x18e3u:SD_GRID);
        }
    }
    /* Exact beat boundaries may fall inside triplet grid cells. */
    for(uint32_t at=((uint32_t)e->view+479u)/480u*480u;at<hi&&at<end;at+=480u){
        int x=x0+(int)((at-e->view)*cw/e->grid);
        unsigned beat=(at%SM_BAR)/480u;
        uint16_t ink=beat?SD_BEAT:SD_ACC;
        sd_rect(c,x,y0,1,bottom-y0,ink);
        if(!beat)sd_label(c,x+1,28,"",at/SM_BAR+1,SD_ACC);
        else sd_label(c,x+1,28,"",beat+1,SD_DIM);
    }
    /* Partial final cell: shade the area beyond the exclusive motif end. */
    if(end>e->view&&end<hi){
        int x=x0+(int)(((end-e->view)*cw+e->grid-1)/e->grid);
        sd_rect(c,x,y0,x0+SE_COLS*cw-x,bottom-y0,0x0841u);
    }
    for(i=0;i<e->n;i++){
        sm_note n=e->notes[i];uint32_t a=n.start,z=a+n.dur;int x,w,y;
        if(n.pitch<e->low||n.pitch>=e->low+SE_ROWS||a>=hi||z<=e->view)continue;
        if(a<e->view)a=e->view;
        if(z>hi)z=hi;
        x=x0+(int)((a-e->view)*cw/e->grid);
        w=x0+(int)(((z-e->view)*cw+e->grid-1)/e->grid)-x;
        y=y0+(int)(e->low+SE_ROWS-1-n.pitch)*rh;
        sd_rect(c,x,y+1,w,rh-2,sd_vel(n.vel));
        if(n.start<e->view)sd_rect(c,x,y+1,w<2?w:2,rh-2,SD_WHITE);
        if((uint32_t)n.start+n.dur>hi)sd_rect(c,x+w-(w<2?w:2),y+1,w<2?w:2,rh-2,SD_WHITE);
        if(i==e->selected)sd_frame(c,x,y,w,rh,SD_WHITE);
    }
    /* Empty/insertion cursor corners do not look like a selected note.
     * When on a sustaining note, retain both note and cursor indications. */
    {
        int x=x0+(int)((e->tick-e->view)/e->grid)*cw,y=y0+(int)(e->low+SE_ROWS-1-e->pitch)*rh;
        sd_rect(c,x,y,4,1,SD_WHITE);sd_rect(c,x,y,1,3,SD_WHITE);
        sd_rect(c,x+cw-4,y,4,1,SD_WHITE);sd_rect(c,x+cw-1,y,1,3,SD_WHITE);
        sd_rect(c,x,y+rh-1,4,1,SD_WHITE);sd_rect(c,x,y+rh-3,1,3,SD_WHITE);
        sd_rect(c,x+cw-4,y+rh-1,4,1,SD_WHITE);sd_rect(c,x+cw-1,y+rh-3,1,3,SD_WHITE);
    }
    /* Playhead rendered last so it remains visible across note blocks. */
    if(play_tick>=e->view&&play_tick<hi&&play_tick<end){
        int x=x0+(int)((play_tick-e->view)*cw/e->grid);
        sd_rect(c,x,y0-1,1,bottom-y0+1,SD_HEAD);
    }
    sd_rect(c,0,181,240,1,SD_GRID);
    {
        int selected=e->selected<e->n;
        sm_note n=selected?e->notes[e->selected]:(sm_note){se_note_start(e,e->offset),e->dur,e->pitch,e->vel};
        int32_t off=selected?n.start%e->grid:(int32_t)n.start-e->tick;
        if(!selected&&n.dur>end-n.start)n.dur=(uint16_t)(end-n.start);
        sd_text(c,4,185,selected?"NOTE":"NEW",SD_ACC);
        if(drum){sd_text(c,36,185,sd_drum_name(n.pitch),SD_TEXT);sd_label(c,58,185,"",n.pitch,SD_TEXT);}
        else{sd_pitch(b,n.pitch);sd_text(c,36,185,b,SD_TEXT);}
        sd_label(c,94,185,"AT ",n.start,SD_TEXT);
        sd_num(b,n.dur);sd_motif_col(c,0,"K1 DUR",b);
        sd_num(b,n.vel);sd_motif_col(c,1,"K2 VEL",b);
        sd_motif_col(c,2,"K3 GRID",sd_motif_grid_name(e->grid));
        if(off<0){b[0]='-';sd_num(b+1,(unsigned)-off);}else if(off){b[0]='+';sd_num(b+1,(unsigned)off);}else sd_num(b,0);
        sd_motif_col(c,3,"K4 OFF",b);
    }
    sd_footer(c,play_tick!=SP_INF?"K1-K4 EDIT / PLAY STOP":"OCT+ ADD  OCT- DEL  PLAY LOOP");
}
static void sd_motif(const se_canvas *c,const se_motif *e,uint32_t play_tick,int drum){
    sd_motif_view(c,e,play_tick,drum?5u:0u,0);
}
/* SONG: six tracks, eight one-bar columns. Keep selected occurrence,
 * edit cursor, planned insertion, start marker and audible playhead
 * visually independent. No flash access from this renderer. */
#define SD_SX 24
#define SD_SY 46
#define SD_SCW 27
#define SD_SRH 22
#define SD_BLOCKED 0xf9c7u
/* Center short IDs; split a five-digit ID into 3+2 on narrow cells.
 * The entire numeric ID remains readable even for one-bar occurrences. */
static void sd_song_id(const se_canvas *c,int x,int y,int w,uint32_t id,uint16_t ink){
    char b[12];unsigned n=0;
    sd_num(b,id);while(b[n])n++;
    if((int)n*6<=w-2)sd_text(c,x+(w-(int)n*6)/2,y+4,b,ink);
    else{char tail[3]={b[3],b[4],0};b[3]=0;
        sd_text(c,x+(w-18)/2,y,b,ink);sd_text(c,x+(w-12)/2,y+8,tail,ink);}
}
static void sd_song_view(const se_canvas *c,const se_song *e,uint32_t play_tick,uint32_t pass){
    const int x0=SD_SX,y0=SD_SY,cw=SD_SCW,rh=SD_SRH,bottom=y0+6*rh;
    uint32_t play_bar=play_tick==SP_INF?SP_INF:play_tick/SM_BAR;
    uint16_t selected=se_occ_at(e);
    int playing=play_tick!=SP_INF;
    int place=se_splace(e);
    unsigned i,j;
    sd_header(c,"SONG",e->id,e->name,e->dirty);
    sd_label(c,4,18,"BPM ",e->bpm,SD_TEXT);
    sd_label(c,70,18,"LEN ",e->length,SD_DIM);
    if(playing){
        sd_label(c,142,18,"B ",play_bar+1u,SD_HEAD);
        sd_label(c,206,18,".",(play_tick%SM_BAR)/480u+1u,SD_HEAD);
    }else sd_text(c,154,18,e->audition?"AUDITION":"STOPPED",e->audition?SD_ACC:SD_DIM);
    for(j=0;j<SE_BARS;j++){
        uint32_t bar=(uint32_t)e->view+j;int x=x0+(int)j*cw;
        if(bar>=65535u)continue;
        if(bar==play_bar)sd_rect(c,x,27,cw-1,17,SD_HEAD);
        sd_song_id(c,x,27,cw-1,bar+1u,bar==play_bar?SD_BG:SD_DIM);
        if(bar==e->start&&e->length){
            sd_rect(c,x+10,42,7,1,SD_WHITE);sd_rect(c,x+11,43,5,1,SD_WHITE);sd_rect(c,x+13,44,1,1,SD_WHITE);
        }
    }
    for(i=0;i<6;i++){
        int y=y0+(int)i*rh;
        uint16_t ink=i==e->track?SD_BG:e->t[i].mute?SD_DIM:SD_TEXT;
        sd_rect(c,0,y,22,rh-1,i==e->track?SD_ACC:SD_GRID);
        sd_label(c,4,y+6,"T",i+1,ink);
        if(e->t[i].mute)sd_rect(c,4,y+16,14,1,ink);
        for(j=0;j<SE_BARS;j++){
            uint32_t bar=(uint32_t)e->view+j;
            sd_rect(c,x0+(int)j*cw,y,cw-1,rh-1,bar>=65535u?SD_BG:bar==play_bar?SD_PLAY:bar>=e->length?0x18e3u:SD_GRID);
        }
    }
    for(i=0;i<e->n;i++){
        se_occ o=e->occ[i];uint32_t a=o.bar,z=a+o.bars;int x,w,y;
        uint16_t fill=e->t[o.track].mute?0x4270u:SD_ACC;
        if(a>=(uint32_t)e->view+SE_BARS||z<=e->view)continue;
        if(a<e->view)a=e->view;
        if(z>(uint32_t)e->view+SE_BARS)z=(uint32_t)e->view+SE_BARS;
        x=x0+(int)(a-e->view)*cw;w=(int)(z-a)*cw-1;y=y0+o.track*rh;
        sd_rect(c,x+1,y+2,w-2,rh-4,fill);
        sd_song_id(c,x+2,y+3,w-4,o.id,SD_BG);
        if(o.bar<e->view)sd_rect(c,x+1,y+2,2,rh-4,SD_WHITE);
        if((uint32_t)o.bar+o.bars>(uint32_t)e->view+SE_BARS)sd_rect(c,x+w-3,y+2,2,rh-4,SD_WHITE);
        if(i==selected)sd_frame(c,x,y,w,rh-1,SD_WHITE);
    }
    /* Planned insertion is only a guide, not a stored occurrence.
     * Use a thin lower rail so an overlap never obscures existing notes. */
    if(!playing&&!e->playing&&!e->audition&&e->pending&&e->pending_bars){
        uint32_t z=(uint32_t)e->bar+e->pending_bars,limit=(uint32_t)e->view+SE_BARS;
        int x=x0+(int)(e->bar-e->view)*cw,y=y0+e->track*rh+rh-3;
        if(z>limit)z=limit;
        if(z>65535u)z=65535u;
        if(z>e->bar){
            int w=(int)(z-e->bar)*cw-1;
            sd_rect(c,x,y,w,2,place==SS_OK?SD_ACC:SD_BLOCKED);
        }
    }
    /* Cursor corners, not a second full block outline. */
    {
        int x=x0+(int)(e->bar-e->view)*cw,y=y0+e->track*rh;
        sd_rect(c,x,y,5,1,SD_WHITE);sd_rect(c,x,y,1,5,SD_WHITE);
        sd_rect(c,x+cw-5,y,5,1,SD_WHITE);sd_rect(c,x+cw-1,y,1,5,SD_WHITE);
        sd_rect(c,x,y+rh-1,5,1,SD_WHITE);sd_rect(c,x,y+rh-5,1,5,SD_WHITE);
        sd_rect(c,x+cw-5,y+rh-1,5,1,SD_WHITE);sd_rect(c,x+cw-1,y+rh-5,1,5,SD_WHITE);
    }
    if(playing&&play_bar>=e->view&&play_bar<(uint32_t)e->view+SE_BARS){
        int x=x0+(int)(play_bar-e->view)*cw+(int)((play_tick%SM_BAR)*cw/SM_BAR);
        sd_rect(c,x,y0,1,bottom-y0,SD_HEAD);
    }
    sd_rect(c,0,179,240,1,SD_GRID);
    sd_label(c,4,183,"M ",e->pending,SD_ACC);
    sd_text(c,58,183,e->pending?e->pending_name:"NO MOTIF",SD_TEXT);
    sd_label(c,182,183,"LEN ",e->pending_bars,SD_DIM);
    if(selected<e->n){
        sd_label(c,4,194,"SEL ",e->occ[selected].id,SD_WHITE);
        sd_label(c,64,194,"L ",e->occ[selected].bars,SD_DIM);
    }else sd_text(c,4,194,"EMPTY",SD_DIM);
    sd_label(c,98,194,"AT ",(uint32_t)e->bar+1u,SD_TEXT);
    if(!playing&&!e->playing&&!e->audition)
        sd_text(c,166,194,place==SS_OK?"ADD OK":place==SS_FULL?"FULL":place==SS_BUSY?"OVERLAP":e->pending?"END LIMIT":"NO MOTIF",place==SS_OK?SD_ACC:SD_BLOCKED);
    else sd_text(c,166,194,e->audition?"PREVIEW":"LOCKED",SD_DIM);
    sd_label(c,4,207,"K1 ",(uint32_t)e->start+1u,SD_TEXT);
    sd_text(c,78,207,e->play_count==0?"K2 ONCE":e->play_count==1?"K2 LOOP":"K2 REPEAT",SD_TEXT);
    if(e->play_count>1)sd_label(c,170,207,"K3 X",e->play_count,SD_TEXT);
    if(playing){
        sd_rect(c,0,218,240,1,SD_GRID);
        sd_label(c,4,224,"PASS ",pass,SD_ACC);
        sd_text(c,132,224,"PLAY STOP",SD_ACC);
    }else sd_footer(c,e->audition?"OCT+ STOP / PLAY SONG":"OCT+ ADD  OCT- DEL  PLAY");
}
static void sd_song(const se_canvas *c,const se_song *e,uint32_t play_bar){
    sd_song_view(c,e,play_bar==SP_INF?SP_INF:play_bar*SM_BAR,1);
}
#endif
