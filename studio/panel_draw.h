/* Portable screens for library, REC, storage and safe management modals.
 * Same 240x240 canvas/font contract as edit_draw.h. No storage access
 * while drawing; caller refreshes cached catalog/stats outside render.
 */
#ifndef STUDIO_PANEL_DRAW_H
#define STUDIO_PANEL_DRAW_H
#include "rec_ui.h"
#include "edit_draw.h"
static void sd_short(const se_canvas *c,int x,int y,const char *s,unsigned max,uint16_t col){
    char b[41];unsigned i=0;if(max>40)max=40;
    while(i<max&&s[i]){b[i]=s[i];i++;}b[i]=0;sd_text(c,x,y,b,col);
}
static void sd_library(const se_canvas *c,const sl_library *l){
    unsigned i;char filter[2]={(char)('A'+l->letter-1),0};
    sd_header(c,l->type==SO_MOTIF?"MOTIFS":"SONGS",l->selected,"LIBRARY",0);
    sd_text(c,4,20,"ID",SD_DIM);sd_text(c,42,20,"NAME",SD_DIM);sd_text(c,122,20,"BAR",SD_DIM);
    sd_text(c,158,20,l->type==SO_MOTIF?"NOTES":"BPM",SD_DIM);
    if(l->type==SO_MOTIF)sd_text(c,198,20,"USES",SD_DIM);
    for(i=0;i<l->n;i++){
        const sl_row *r=&l->row[i];int y=33+(int)i*19;uint16_t ink=SD_TEXT;
        if(r->id==l->selected){sd_rect(c,2,y-2,236,17,SD_ACC);ink=SD_WHITE;}
        sd_label(c,4,y,"",r->id,ink);sd_short(c,42,y,r->name,13,ink);
        sd_label(c,122,y,"",r->bars,ink);
        if(l->type==SO_MOTIF){
            sd_label(c,158,y,"",r->notes,ink);sd_label(c,198,y,"",r->uses,ink);
        }else sd_label(c,158,y,"",r->bpm,ink);
    }
    if(!l->n)sd_text(c,4,44,"NO MATCHING OBJECTS",SD_DIM);
    sd_rect(c,0,188,240,1,SD_GRID);
    sd_label(c,4,195,"MATCH ",l->total,SD_TEXT);
    sd_text(c,98,195,"K2",SD_DIM);sd_text(c,118,195,l->letter?filter:"ALL",SD_ACC);
    if(l->type==SO_MOTIF){
        sd_text(c,4,208,"K3 BARS",SD_DIM);
        if(l->bars)sd_label(c,50,208,"",l->bars,SD_ACC);else sd_text(c,50,208,"ALL",SD_ACC);
        sd_text(c,100,208,"K4",SD_DIM);sd_text(c,120,208,l->usage==SL_USED?"USED":l->usage==SL_UNUSED?"UNUSED":"ALL",SD_ACC);
    }
    sd_footer(c,"K1 PAGE  PRESET SELECT  OCT+ OPEN");
}
static const char *sd_mode(unsigned m){return m==SR_SINGLE?"SINGLE":m==SR_REPLACE?"REPLACE":"OVERDUB";}
static const char *sd_grid_name(unsigned n){
    switch(n){case 0:return "OFF";case 480:return "1/4";case 320:return "1/4T";case 240:return "1/8";
    case 160:return "1/8T";case 120:return "1/16";case 80:return "1/16T";case 60:return "1/32";default:return "1/32T";}
}
static void sd_card(const se_canvas *c,unsigned k,const char *title,const char *value){
    int x=4+(int)(k%2)*118,y=44+(int)(k/2)*57;
    sd_rect(c,x,y,114,53,SD_GRID);sd_label(c,x+4,y+5,"K",k+1,SD_DIM);
    sd_text(c,x+24,y+5,title,SD_TEXT);sd_short(c,x+4,y+28,value,17,SD_ACC);
}
/* Instrument pages use four tall parameter columns, the same order as
 * the hardware knobs. Discrete domains span the entire height; signed
 * domains fill from zero. Each column has a bounded title/value label. */
static void sd_col_text(const se_canvas *c,unsigned k,int y,const char *text,uint16_t ink){
    char b[10];unsigned n=0;
    while(n<9&&text[n]){b[n]=text[n];n++;}b[n]=0;
    sd_text(c,(int)k*60+(60-(int)n*6)/2,y,b,ink);
}
static void sd_vbar(const se_canvas *c,unsigned k,const char *title,int value,int lo,int hi,const char *label){
    int x=4+(int)k*60,y=55,h=128,fill,zero;
    sd_rect(c,x,y,52,h,hi>lo?SD_GRID:SD_BG);
    sd_col_text(c,k,38,title,hi>lo?SD_TEXT:SD_DIM);
    sd_col_text(c,k,193,label,hi>lo?SD_WHITE:SD_DIM);
    {char b[3]={'K',(char)('1'+k),0};sd_col_text(c,k,207,b,SD_DIM);}
    if(hi<=lo){sd_frame(c,x,y,52,h,SD_GRID);return;}
    value=se_clamp(value,lo,hi);
    fill=(int)((int32_t)(value-lo)*(h-2)/(hi-lo));
    if(lo<0&&hi>0){
        zero=(int)((int32_t)(-lo)*(h-2)/(hi-lo));
        sd_rect(c,x+1,y+h-1-zero,50,1,SD_WHITE);
        if(fill>zero)sd_rect(c,x+2,y+h-1-fill,48,fill-zero,SD_ACC);
        else if(fill<zero)sd_rect(c,x+2,y+h-1-zero,48,zero-fill,SD_ACC);
    }else if(fill)sd_rect(c,x+2,y+h-1-fill,48,fill,SD_ACC);
    sd_frame(c,x,y,52,h,SD_DIM);
}
static void sd_signed(char *b,int v){
    if(v<0){*b++='-';v=-v;}else if(v>0)*b++='+';
    sd_num(b,(unsigned)v);
}
static void sd_pan(char *b,unsigned pan){
    if(pan==64){b[0]='C';b[1]=0;return;}
    *b++=pan<64?'L':'R';sd_num(b,pan<64?64-pan:pan-64);
}
static void sd_rec(const se_canvas *c,const ru_ui *u){
    const sr_rec *r=u->r;char b[16];uint32_t pos=0,bar=1;unsigned beat=0;
    sd_header(c,u->page?"BACKING":"REC",u->cfg.motif,u->name,0);
    sd_label(c,4,22,"T",u->cfg.track+1,SD_ACC);
    sd_text(c,36,22,r->state==SR_COUNTIN?"COUNT-IN":r->state==SR_RECORD?"RECORDING":r->state==SR_REVIEW?"REVIEW":u->armed?"ARMED":u->preview?"PREVIEW":"READY",SD_TEXT);
    sd_label(c,174,22,"BPM ",ru_active(u)?r->cfg.bpm:u->cfg.bpm,SD_DIM);
    if(!u->page){
        sd_num(b,u->cfg.bars);sd_card(c,0,"LENGTH",b);
        sd_card(c,1,"QUANTIZE",sd_grid_name(u->cfg.grid));
        sd_num(b,u->cfg.countin);sd_card(c,2,"COUNT-IN",u->cfg.countin?b:"OFF");
        sd_card(c,3,"MODE",sd_mode(u->cfg.mode));
    }else{
        sd_card(c,0,"SONG",u->cfg.back_song?u->back_name:"NONE");
        sd_num(b,(uint32_t)u->cfg.back_first+1);sd_card(c,1,"START BAR",u->cfg.back_song?b:"-");
        sd_num(b,u->cfg.back_last);sd_card(c,2,"END BAR",u->cfg.back_song?b:"-");
        sd_card(c,3,"BACKING",u->back_on?"ON":"OFF");
    }
    if(r->state==SR_RECORD){pos=r->tick-r->origin;bar=pos/SM_BAR+1;beat=(pos%SM_BAR)/480;}
    if(r->state==SR_COUNTIN){bar=r->cfg.countin-r->tick/SM_BAR;beat=(r->tick%SM_BAR)/480;}
    sd_label(c,4,164,"BAR ",bar,SD_TEXT);sd_label(c,82,164,"PASS ",r->passes+1,SD_TEXT);
    for(unsigned i=0;i<4;i++)sd_rect(c,176+(int)i*15,161,12,12,ru_active(u)&&i==beat?SD_ACC:SD_GRID);
    sd_label(c,4,183,"VOX ",u->voices,SD_TEXT);sd_label(c,76,183,"CPU ",u->cpu,SD_TEXT);sd_label(c,150,183,"STEALS ",u->steals,SD_TEXT);
    sd_label(c,4,199,"NOTES ",r->n,SD_DIM);
    if(r->error)sd_text(c,100,199,"RECORDING LIMIT / ERROR",SD_WHITE);
    sd_footer(c,"REC ARM   PLAY START/STOP");
}
static void sd_storage(const se_canvas *c,const sl_stats *v){
    unsigned w=(unsigned)(v->heap.used*220u/SS_BYTES);
    sd_header(c,"STORAGE",0,"GLO",0);
    sd_label(c,8,29,"USED BYTES ",v->heap.used,SD_TEXT);sd_label(c,8,48,"FREE BYTES ",v->heap.free,SD_TEXT);
    sd_rect(c,8,67,220,14,SD_GRID);sd_rect(c,8,67,(int)w,14,SD_ACC);
    sd_label(c,8,98,"MOTIFS ",v->visible_motifs,SD_TEXT);sd_label(c,8,120,"SONGS ",v->heap.songs,SD_TEXT);
    sd_label(c,8,142,"NOTES ",v->notes,SD_TEXT);sd_label(c,8,164,"REFERENCES ",v->refs,SD_TEXT);
    sd_label(c,8,190,"LARGEST FREE ",v->heap.largest,SD_DIM);
    sd_footer(c,"LOGICAL DATA POOL");
}
static void sd_menu(const se_canvas *c,const sg_manager *g,unsigned selected){
    static const char *const ops[]={"SAVE","SAVE AS NEW","RENAME","CREATE NEW","DELETE","CANCEL"};
    sd_header(c,"SAVE",sg_id(g),g->type==SO_MOTIF?"MOTIF":"SONG",sg_dirty(g));
    for(unsigned i=0;i<6;i++){int y=36+(int)i*28;
        sd_rect(c,6,y,228,23,i==selected?SD_ACC:SD_GRID);sd_text(c,12,y+8,ops[i],SD_WHITE);}
    sd_footer(c,"SELECT OPTION   OCT+ OK");
}
static void sd_modal(const se_canvas *c,const sg_manager *g){
    sd_rect(c,0,0,240,240,SD_BG);
    if(g->modal==SG_MODAL_DIRTY){
        sd_text(c,8,22,"UNSAVED CHANGES",SD_ACC);sd_text(c,8,52,"SAVE BEFORE SWITCHING?",SD_TEXT);
        {static const char *const options[]={"SAVE","DISCARD","CANCEL"};
         unsigned i;for(i=0;i<3;i++){int y=87+(int)i*28;
            sd_rect(c,4,y,232,24,g->choice==i?SD_ACC:SD_GRID);
            sd_text(c,8,y+8,options[i],SD_WHITE);}}
        sd_text(c,8,202,"OCT+ OK  OCT- CANCEL",SD_DIM);
    }else if(g->modal==SG_MODAL_DELETE){
        sd_text(c,8,22,g->type==SO_MOTIF?"DELETE MOTIF?":"DELETE SONG?",SD_ACC);
        sd_label(c,8,48,"ID ",g->delete_id,SD_TEXT);
        if(g->type==SO_MOTIF){sd_label(c,8,74,"SONGS AFFECTED ",g->affected.songs,SD_TEXT);sd_label(c,8,98,"REFERENCES REMOVED ",g->affected.refs,SD_TEXT);sd_text(c,8,124,"GAPS REMAIN. NO SHIFT.",SD_DIM);}
        else sd_text(c,8,74,"MOTIFS WILL BE RETAINED",SD_DIM);
        sd_rect(c,4,141,232,24,g->choice==0?SD_ACC:SD_GRID);sd_text(c,8,149,"DELETE",SD_WHITE);
        sd_rect(c,4,169,232,24,g->choice==1?SD_ACC:SD_GRID);sd_text(c,8,177,"CANCEL",SD_WHITE);
        sd_text(c,8,210,"OCT+ OK  OCT- CANCEL",SD_TEXT);
    }else if(g->modal==SG_MODAL_CLEAR){
        sd_text(c,8,20,"CLEAR ITEMS?",SD_ACC);
        if(g->type==SO_MOTIF)sd_label(c,8,40,"SAVED SONG USES ",g->affected.refs,SD_DIM);
        sd_text(c,8,56,"INCLUDES PAGE SPILLOVER",SD_DIM);
        for(unsigned i=0;i<3;i++){
            int y=82+(int)i*36;
            sd_rect(c,4,y,232,28,g->choice==i?SD_ACC:SD_GRID);
            sd_text(c,8,y+10,i==0?"CLEAR PAGE":i==2?"CANCEL":g->type==SO_MOTIF?"CLEAR MOTIF":"CLEAR TRACK",SD_WHITE);
            if(i<2)sd_label(c,180,y+10,"",i?g->clear_all:g->clear_page,SD_WHITE);
        }
        sd_text(c,8,210,"OCT+ OK  OCT- CANCEL",SD_TEXT);
    }else if(g->modal==SG_MODAL_NAME){
        unsigned i;
        sd_text(c,8,22,g->name_op==SG_SAVE_NEW?"SAVE AS NEW":"RENAME",SD_ACC);
        for(i=0;i<16;i++){int x=8+(int)i*14;char b[2]={g->name[i]?g->name[i]:' ',0};
            sd_rect(c,x,80,12,26,i==g->cursor?SD_ACC:SD_GRID);sd_text(c,x+3,90,b,SD_WHITE);}
        sd_text(c,8,130,"SELECT POSITION / K1 CHARACTER",SD_DIM);sd_text(c,8,188,"OCT+ OK  OCT- CANCEL",SD_TEXT);
    }
}
static void sd_review(const se_canvas *c,const ru_ui *u){
    const sr_rec *r=u->r;
    sd_header(c,"TAKE",u->cfg.motif,u->name,0);
    sd_label(c,8,32,"COMPLETED PASSES ",r->passes,SD_TEXT);
    sd_rect(c,6,52,228,28,u->choice==SR_CURRENT?SD_ACC:SD_GRID);sd_label(c,12,62,"CURRENT NOTES ",r->n,SD_WHITE);
    if(r->cfg.mode==SR_REPLACE&&r->has_last){
        sd_rect(c,6,86,228,28,u->choice==SR_LAST?SD_ACC:SD_GRID);sd_label(c,12,96,"LAST NOTES ",r->last_n,SD_WHITE);
    }
    sd_text(c,8,131,u->empty_confirm?"CONFIRM EMPTY REPLACEMENT?":"ACCEPT / RETRY / CANCEL",SD_TEXT);
    sd_text(c,8,158,"ORIGINAL SAVED MOTIF IS SAFE",SD_DIM);
    sd_text(c,8,224,"SELECT TAKE   OCT+ ACCEPT",SD_ACC);
}
#endif
