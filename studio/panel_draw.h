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
static void sd_library_view(const se_canvas *c,const sl_library *l,uint16_t active){
    char filter[2]={(char)('A'+l->letter-1),0};
    const sl_row *selected=0;int motif=l->type==SO_MOTIF;
    sd_header(c,motif?"EDIT 2/2":"SEQ 2/2",l->selected,motif?"MOTIFS":"SONGS",0);
    sd_text(c,4,20,"ID",SD_DIM);sd_text(c,43,20,"NAME",SD_DIM);
    sd_text(c,116,20,"BARS",SD_DIM);sd_text(c,152,20,motif?"NOTES":"BPM",SD_DIM);
    if(motif)sd_text(c,196,20,"USES",SD_DIM);
    for(unsigned i=0;i<l->n;i++){
        const sl_row *r=&l->row[i];int y=33+(int)i*18;uint16_t ink=SD_TEXT;
        if(r->id==l->selected){sd_rect(c,2,y-2,236,16,SD_ACC);ink=SD_BG;selected=r;}
        else if(i&1u)sd_rect(c,2,y-2,236,16,0x18e3u);
        sd_label(c,4,y,"",r->id,ink);
        if(r->id==active)sd_rect(c,36,y,3,7,r->id==l->selected?SD_BG:SD_ACC);
        sd_short(c,43,y,r->name,12,ink);
        sd_label(c,116,y,"",r->bars,ink);
        sd_label(c,152,y,"",motif?r->notes:r->bpm,ink);
        if(motif)sd_label(c,196,y,"",r->uses,ink);
    }
    if(!l->n){sd_text(c,4,48,"NO MATCHING OBJECTS",SD_TEXT);
        sd_text(c,4,66,"CHANGE FILTERS OR HOLD OCT+",SD_DIM);}
    sd_rect(c,0,176,240,1,SD_GRID);
    if(selected){
        sd_short(c,4,181,selected->name,16,SD_WHITE);
        sd_label(c,134,181,"MATCH ",l->total,SD_DIM);
    }else sd_label(c,4,181,"MATCH ",l->total,SD_DIM);
    sd_text(c,4,195,"K1 PAGE",SD_DIM);sd_text(c,66,195,"K2 A-Z",SD_DIM);
    sd_text(c,110,195,l->letter?filter:"ALL",SD_ACC);
    if(motif){
        sd_text(c,4,208,"K3 BARS",SD_DIM);
        if(l->bars)sd_label(c,50,208,"",l->bars,SD_ACC);else sd_text(c,50,208,"ALL",SD_ACC);
        sd_text(c,100,208,"K4",SD_DIM);sd_text(c,120,208,l->usage==SL_USED?"USED":l->usage==SL_UNUSED?"UNUSED":"ALL",SD_ACC);
    }else sd_text(c,4,208,"PRESET / SELECT BROWSE",SD_DIM);
    sd_footer(c,"OCT+ OPEN / HOLD + NEW / OCT- BACK");
}
static void sd_library(const se_canvas *c,const sl_library *l){sd_library_view(c,l,0);}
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
/* REC/BACKING use compact four-column meters, leaving room for a
 * clear transport status, beat lamps and capture diagnostics. */
static void sd_rec_bar(const se_canvas *c,unsigned k,const char *name,unsigned v,unsigned lo,unsigned hi,const char *value,int locked){
    int x=4+(int)k*60,h=65;
    uint16_t ink=locked?SD_DIM:SD_ACC;
    sd_col_text(c,k,59,name,hi>lo?SD_TEXT:SD_DIM);
    sd_rect(c,x,72,52,h,hi>lo?SD_GRID:SD_BG);
    if(hi>lo){int fill=(int)((uint32_t)(se_clamp(v,lo,hi)-lo)*(h-2)/(hi-lo));
        if(fill)sd_rect(c,x+2,72+h-1-fill,48,fill,ink);}
    sd_frame(c,x,72,52,h,SD_GRID);
    sd_col_text(c,k,142,value,hi>lo?SD_WHITE:SD_DIM);
    {char key[3]={'K',(char)('1'+k),0};sd_col_text(c,k,153,key,SD_DIM);}
}
static unsigned sd_rec_grid_index(unsigned grid){
    static const uint16_t values[]={0,480,320,240,160,120,80,60,40};
    for(unsigned i=0;i<9;i++)if(grid==values[i])return i;
    return 0;
}
static void sd_rec(const se_canvas *c,const ru_ui *u){
    const sr_rec *r=u->r;char b[16];uint32_t pos=0,bar=1,span=0;
    unsigned beat=0,active=ru_active(u),locked=ru_locked(u);
    unsigned bpm=active?r->cfg.bpm:u->preview?u->cfg.bpm:u->back_on&&u->back_bpm?u->back_bpm:u->cfg.bpm;
    uint16_t status=r->state==SR_RECORD?SD_BLOCKED:r->state==SR_COUNTIN||u->armed?SD_HEAD:u->preview?SD_ACC:SD_DIM;
    sd_header(c,u->page?"BCK 2/2":"REC 1/2",u->cfg.motif,u->name,0);
    sd_label(c,4,20,"T",u->cfg.track+1,SD_ACC);
    sd_label(c,32,20,"BPM ",bpm,SD_TEXT);
    sd_text(c,112,20,u->back_on?"BACKING ON":"BACKING OFF",SD_DIM);
    sd_rect(c,4,33,232,20,SD_GRID);
    sd_text(c,9,39,r->state==SR_COUNTIN?"COUNT-IN":r->state==SR_RECORD?"RECORDING":u->armed?"ARMED":u->preview?"PREVIEW":"READY",status);
    sd_text(c,142,39,locked?"PARAM LOCK":"MIDI ALL CH",SD_DIM);
    if(!u->page){
        sd_num(b,u->cfg.bars);sd_rec_bar(c,0,"LENGTH",u->cfg.bars,1,32,b,locked);
        sd_rec_bar(c,1,"QUANT",sd_rec_grid_index(u->cfg.grid),0,8,sd_grid_name(u->cfg.grid),locked);
        sd_num(b,u->cfg.countin);sd_rec_bar(c,2,"COUNT-IN",u->cfg.countin,0,4,u->cfg.countin?b:"OFF",locked);
        sd_rec_bar(c,3,"MODE",u->cfg.mode,0,2,sd_mode(u->cfg.mode),locked);
    }else{
        sd_num(b,u->cfg.back_song);
        /* Song IDs are sparse: no artificial numeric-range meter. */
        sd_rec_bar(c,0,"SONG",0,0,0,u->cfg.back_song?b:"NONE",locked);
        sd_num(b,(uint32_t)u->cfg.back_first+1);sd_rec_bar(c,1,"START",u->cfg.back_first+1,1,u->back_bars,u->cfg.back_song?b:"-",locked);
        sd_num(b,u->cfg.back_last);sd_rec_bar(c,2,"END",u->cfg.back_last,1,u->back_bars,u->cfg.back_song?b:"-",locked);
        sd_rec_bar(c,3,"BACKING",u->back_on,0,u->cfg.back_song?1:0,u->back_on?"ON":"OFF",locked);
    }
    if(r->state==SR_RECORD){pos=r->tick-r->origin;span=r->length;bar=pos/SM_BAR+1;beat=(pos%SM_BAR)/480;}
    if(r->state==SR_COUNTIN){pos=r->tick;span=(uint32_t)r->cfg.countin*SM_BAR;bar=r->cfg.countin-r->tick/SM_BAR;beat=(r->tick%SM_BAR)/480;}
    if(u->page&&!active&&!u->preview){
        sd_short(c,4,165,u->cfg.back_song?u->back_name:"NO BACKING SONG",24,SD_TEXT);
        if(u->cfg.back_song)sd_label(c,160,165,"LEN ",u->cfg.back_last-u->cfg.back_first,SD_DIM);
        sd_label(c,4,182,"T",u->cfg.track+1,SD_ACC);sd_text(c,28,182,"BACKING TRACK EXCLUDED",SD_DIM);
    }else{
        sd_label(c,4,165,r->state==SR_COUNTIN?"LEFT ":"BAR ",bar,SD_TEXT);
        sd_label(c,76,165,"PASS ",active?r->passes+1:1,SD_TEXT);
        for(unsigned i=0;i<4;i++)sd_rect(c,176+(int)i*15,162,12,12,active&&i==beat?status:SD_GRID);
        sd_rect(c,4,179,232,7,SD_GRID);
        if(span)sd_rect(c,4,179,(int)((pos>span?span:pos)*232u/span),7,status);
    }
    sd_label(c,4,192,"VOX ",u->voices,SD_DIM);sd_label(c,76,192,"CPU ",u->cpu,SD_DIM);sd_label(c,150,192,"STEALS ",u->steals,SD_DIM);
    if(active)sd_label(c,4,205,"NOTES ",r->n,SD_TEXT);
    else sd_text(c,4,205,"SELECT PAGE / ALGORITHM TRACK",SD_DIM);
    if(active&&r->error)sd_text(c,100,205,"RECORDING LIMIT",SD_BLOCKED);
    sd_footer(c,active||u->preview?"PLAY STOP":u->armed?"PLAY RECORD / REC DISARM":"REC ARM / PLAY PREVIEW");
}
static void sd_storage(const se_canvas *c,const sl_stats *v){
    unsigned w=(unsigned)(v->heap.used*220u/SS_BYTES);
    sd_header(c,"GLO 2/3",0,"STORAGE",0);
    sd_label(c,8,29,"USED BYTES ",v->heap.used,SD_TEXT);sd_label(c,8,48,"FREE BYTES ",v->heap.free,SD_TEXT);
    sd_rect(c,8,67,220,14,SD_GRID);sd_rect(c,8,67,(int)w,14,SD_ACC);
    sd_label(c,8,98,"MOTIFS ",v->visible_motifs,SD_TEXT);sd_label(c,8,120,"SONGS ",v->heap.songs,SD_TEXT);
    sd_label(c,8,142,"NOTES ",v->notes,SD_TEXT);sd_label(c,8,164,"REFERENCES ",v->refs,SD_TEXT);
    sd_label(c,8,190,"LARGEST FREE ",v->heap.largest,SD_DIM);
    sd_footer(c,"SELECT PAGE / HOLD GLO MONITOR");
}
static void sd_menu(const se_canvas *c,const sg_manager *g,unsigned selected){
    static const char *const ops[]={"SAVE","SAVE AS NEW","RENAME","CREATE NEW","DELETE","CANCEL"};
    static const char *const hints[]={"WRITE CURRENT OBJECT","COPY TO NEXT FREE ID","EDIT NAME / SAVE AFTER","START EMPTY OBJECT","REMOVE SAVED OBJECT","RETURN WITHOUT CHANGE"};
    int motif=g->type==SO_MOTIF;
    sd_header(c,"SAVE",sg_id(g),motif?"MOTIF":"SONG",sg_dirty(g));
    sd_short(c,4,20,motif?g->m.name:g->song.name,16,SD_WHITE);
    sd_text(c,134,20,sg_dirty(g)?"UNSAVED":"SAVED",sg_dirty(g)?SD_HEAD:SD_DIM);
    for(unsigned i=0;i<6;i++){
        int y=36+(int)i*25;
        uint16_t ink=i==selected?SD_BG:i==SG_DELETE?SD_BLOCKED:SD_TEXT;
        sd_rect(c,4,y,232,22,i==selected?SD_ACC:SD_GRID);
        sd_text(c,10,y+7,ops[i],ink);
    }
    sd_text(c,4,194,hints[selected<6?selected:SG_CANCEL],SD_DIM);
    if(selected==SG_DELETE&&sg_dirty(g))sd_text(c,4,205,"SAVE OR DISCARD EDITS FIRST",SD_BLOCKED);
    else sd_text(c,4,205,"SELECT / K1 CHOOSE",SD_DIM);
    sd_footer(c,"OCT+ OK / OCT- CANCEL");
}
static void sd_modal(const se_canvas *c,const sg_manager *g){
    sd_header(c,"CONFIRM",sg_id(g),g->type==SO_MOTIF?"MOTIF":"SONG",sg_dirty(g));
    if(g->modal==SG_MODAL_DIRTY){
        sd_text(c,8,22,"UNSAVED CHANGES",SD_HEAD);sd_text(c,8,52,"SAVE BEFORE SWITCHING?",SD_TEXT);
        {static const char *const options[]={"SAVE","DISCARD","CANCEL"};
         unsigned i;for(i=0;i<3;i++){int y=87+(int)i*28;
            sd_rect(c,4,y,232,24,g->choice==i?SD_ACC:SD_GRID);
            sd_text(c,8,y+8,options[i],SD_WHITE);}}
        sd_text(c,8,202,"OCT+ OK  OCT- CANCEL",SD_DIM);
    }else if(g->modal==SG_MODAL_DELETE){
        sd_text(c,8,22,g->type==SO_MOTIF?"DELETE MOTIF?":"DELETE SONG?",SD_ACC);
        sd_label(c,8,48,"ID ",g->delete_id,SD_TEXT);
        sd_short(c,70,48,g->type==SO_MOTIF?g->m.name:g->song.name,16,SD_TEXT);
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
        sd_text(c,8,130,"SELECT POSITION / K1 CHARACTER",SD_DIM);sd_text(c,8,156,g->name_op==SG_SAVE_NEW?"COPY TO NEXT FREE ID":"RENAME IN EDITOR / SAVE LATER",SD_DIM);sd_footer(c,"OCT+ OK / OCT- CANCEL");
    }
}
static void sd_review(const se_canvas *c,const ru_ui *u){
    const sr_rec *r=u->r;int last=r->cfg.mode==SR_REPLACE&&r->has_last;
    sd_header(c,"REVIEW",u->cfg.motif,u->name,0);
    sd_text(c,4,20,sd_mode(r->cfg.mode),SD_ACC);
    sd_label(c,90,20,"LEN ",r->cfg.bars,SD_TEXT);
    sd_label(c,160,20,"PASSES ",r->passes,SD_DIM);
    for(unsigned i=0;i<2;i++){
        int y=38+(int)i*47,available=i==0||last,selected=available&&u->choice==i;
        sd_rect(c,4,y,232,42,selected?SD_ACC:SD_GRID);
        sd_text(c,10,y+6,i?"LAST COMPLETE":"CURRENT TAKE",available?(selected?SD_BG:SD_TEXT):SD_DIM);
        if(available)sd_label(c,10,y+23,"NOTES ",i?r->last_n:r->n,selected?SD_BG:SD_WHITE);
        else sd_text(c,10,y+23,"UNAVAILABLE",SD_DIM);
        if(selected)sd_frame(c,4,y,232,42,SD_WHITE);
    }
    if(r->error)sd_text(c,4,134,"RECORDING LIMIT / ERROR",SD_BLOCKED);
    else sd_text(c,4,134,"SELECT / K1 CHOOSE TAKE",SD_DIM);
    sd_text(c,4,152,u->empty_confirm?"EMPTY TAKE: OCT+ AGAIN":"OCT+ ACCEPT INTO EDITOR",u->empty_confirm?SD_BLOCKED:SD_ACC);
    sd_text(c,4,168,"OCT- DISCARD  /  HOLD REC RETRY",SD_TEXT);
    sd_text(c,4,187,"ORIGINAL SAVED MOTIF UNCHANGED",SD_DIM);
    sd_text(c,4,201,"SAVE AFTER ACCEPT TO KEEP TAKE",SD_DIM);
    sd_footer(c,"OCT+ ACCEPT / OCT- DISCARD");
}
#endif
