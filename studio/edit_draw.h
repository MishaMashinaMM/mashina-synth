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
/* Piano roll: 16 pitches, 16 divisions. Pitch ascends upwards. */
static void sd_motif(const se_canvas *c,const se_motif *e,uint32_t play_tick,int drum){
    const int x0=30,y0=28,cw=13,rh=10;unsigned i,j;uint32_t hi=e->view+16u*e->grid;char b[12];
    sd_header(c,"MOTIF",e->id,e->name,e->dirty);
    sd_label(c,4,18,"BAR ",e->view/SM_BAR+1,SD_DIM);
    sd_label(c,104,18,"GRID ",e->grid,SD_DIM);sd_label(c,182,18,"L ",e->bars,SD_DIM);
    for(i=0;i<16;i++){
        unsigned p=e->low+15-i;int y=y0+(int)i*rh;
        if(drum){
            const char *n=p==36?"KIK":p==38?"SNR":p==42?"CHH":p==46?"OHH":p==39?"CLP":0;
            if(n)sd_text(c,1,y+1,n,SD_TEXT);else sd_label(c,1,y+1,"",p,SD_DIM);
        }else{sd_pitch(b,p);sd_rect(c,0,y,29,rh-1,sd_black(p)?0x2104u:0x9cf3u);sd_text(c,1,y+1,b,sd_black(p)?SD_TEXT:SD_BG);}
        for(j=0;j<16;j++){
            uint32_t at=e->view+j*e->grid;
            sd_rect(c,x0+(int)j*cw,y,cw-1,rh-1,at>=e->bars*SM_BAR?0x0841u:sd_black(p)?0x18e3u:SD_GRID);
        }
    }
    if(play_tick>=e->view&&play_tick<hi){
        int x=x0+(int)((play_tick-e->view)*cw/e->grid);
        sd_rect(c,x,y0,1,160,SD_PLAY);
    }
    for(i=0;i<e->n;i++){
        sm_note n=e->notes[i];uint32_t a=n.start,z=a+n.dur;int x,w,y;
        if(n.pitch<e->low||n.pitch>=e->low+16||a>=hi||z<=e->view)continue;
        if(a<e->view)a=e->view;
        if(z>hi)z=hi;
        x=x0+(int)((a-e->view)*cw/e->grid);
        w=x0+(int)(((z-e->view)*cw+e->grid-1)/e->grid)-x;
        y=y0+(int)(e->low+15-n.pitch)*rh;
        sd_rect(c,x,y+1,w,rh-2,sd_vel(n.vel));
        if(n.start<e->view)sd_rect(c,x,y+1,2,rh-2,SD_WHITE);
        if((uint32_t)n.start+n.dur>hi)sd_rect(c,x+w-2,y+1,2,rh-2,SD_WHITE);
        if(i==e->selected)sd_frame(c,x,y,w,rh,SD_WHITE);
    }
    sd_frame(c,x0+(int)((e->tick-e->view)/e->grid)*cw,y0+(int)(e->low+15-e->pitch)*rh,cw,rh,SD_WHITE);
    sd_rect(c,0,191,240,1,SD_GRID);
    {sm_note n=e->selected<e->n?e->notes[e->selected]:(sm_note){se_note_start(e,e->offset),e->dur,e->pitch,e->vel};
     sd_pitch(b,n.pitch);sd_text(c,4,196,b,SD_TEXT);sd_label(c,40,196,"T ",n.start,SD_TEXT);
     sd_label(c,106,196,"D ",n.dur,SD_TEXT);sd_label(c,178,196,"V ",n.vel,SD_TEXT);}
    sd_text(c,4,209,"K1 DUR  K2 VEL  K3 GRID  K4 OFF",SD_DIM);
    sd_footer(c,"OCT+ ADD  OCT- DEL  PLAY LOOP");
}
/* SONG: six tracks x eight one-bar columns, marker layers independent. */
static void sd_song(const se_canvas *c,const se_song *e,uint32_t play_bar){
    const int x0=24,y0=36,cw=27,rh=25;unsigned i,j;uint16_t selected=se_occ_at(e);
    sd_header(c,"SONG",e->id,e->name,e->dirty);
    sd_label(c,4,18,"BPM ",e->bpm,SD_DIM);sd_label(c,76,18,"LEN ",e->length,SD_DIM);
    sd_label(c,152,18,"START ",(uint32_t)e->start+1,SD_ACC);
    for(j=0;j<8;j++){
        uint32_t bar=e->view+j;
        if(bar<65535)sd_label(c,x0+(int)j*cw,27,"",bar+1,SD_DIM);
        if(bar==e->start&&e->length){
            int x=x0+(int)j*cw+16;
            sd_rect(c,x,24,5,1,SD_WHITE);sd_rect(c,x+1,25,3,1,SD_WHITE);sd_rect(c,x+2,26,1,1,SD_WHITE);
        }
    }
    for(i=0;i<6;i++){
        int y=y0+(int)i*rh;sd_label(c,2,y+8,"T",i+1,i==e->track?SD_ACC:SD_TEXT);
        for(j=0;j<8;j++)sd_rect(c,x0+(int)j*cw,y,cw-1,rh-1,e->view+j==play_bar?SD_PLAY:SD_GRID);
    }
    for(i=0;i<e->n;i++){
        se_occ o=e->occ[i];uint32_t a=o.bar,z=a+o.bars;int x,w,y;char b[12];
        if(a>=e->view+8u||z<=e->view)continue;
        if(a<e->view)a=e->view;
        if(z>e->view+8u)z=e->view+8u;
        x=x0+(int)(a-e->view)*cw;w=(int)(z-a)*cw-1;y=y0+o.track*rh;
        sd_rect(c,x+1,y+2,w-2,rh-4,SD_ACC);sd_num(b,o.id);
        if(w>=6*(int)(o.id>=10000?5:o.id>=1000?4:o.id>=100?3:o.id>=10?2:1)+4)sd_text(c,x+3,y+8,b,SD_BG);
        if(o.bar<e->view)sd_rect(c,x+1,y+2,2,rh-4,SD_WHITE);
        if((uint32_t)o.bar+o.bars>e->view+8u)sd_rect(c,x+w-3,y+2,2,rh-4,SD_WHITE);
        if(i==selected)sd_frame(c,x,y,w,rh-1,SD_WHITE);
    }
    if(play_bar>=e->view&&play_bar<e->view+8u)
        sd_rect(c,x0+(int)(play_bar-e->view)*cw,y0,1,150,SD_PLAY);
    sd_frame(c,x0+(int)(e->bar-e->view)*cw,y0+e->track*rh,cw,rh,SD_WHITE);
    sd_rect(c,0,190,240,1,SD_GRID);
    sd_label(c,4,195,"M ",e->pending,SD_ACC);sd_label(c,74,195,"BARS ",e->pending_bars,SD_TEXT);
    sd_label(c,146,195,"AT ",(uint32_t)e->bar+1,SD_TEXT);
    sd_text(c,4,207,e->pending_name,SD_ACC);
    sd_text(c,114,207,e->audition?"AUDITION":"K1 START",SD_DIM);
    sd_rect(c,0,218,240,1,SD_GRID);
    if(e->play_count<2)sd_text(c,4,224,e->play_count?"K2 LOOP":"K2 ONCE",SD_ACC);
    else{sd_text(c,4,224,"K2 REPEAT",SD_ACC);sd_label(c,76,224,"K3 X",e->play_count,SD_ACC);}
    sd_text(c,162,224,"PLAY / STOP",SD_DIM);
}
#endif
