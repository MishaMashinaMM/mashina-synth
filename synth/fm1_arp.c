/* SPDX-License-Identifier: GPL-3.0-only */
static uint8_t ms_arp_page;
static uint32_t ms_arp_sig=UINT32_MAX;
static void ms_arp_turn(unsigned k,int32_t delta)
{
    if(k>=4||!delta||song.sel>=MS_TRACKS)return;
    unsigned t=song.sel,j=4*ms_arp_page+k,id=ms_arp_ids[j];
    const param_desc_t *d=&TP[id];int32_t hi=j?d->max:14;
    int32_t old=trk[t].p[id],next=clamp(old+accel(EN_K1+k,delta,hi-d->min),d->min,hi);
    if(next==old)return;
    uint32_t irq=irq_save();
    if(j==0)midi_silence_track(t);
    trk[t].p[id]=(int16_t)next;
    if(j==6&&!next&&!trk[t].arp_phys){trk[t].nheld=0;arp_off(&trk[t]);}
    irq_restore(irq);ui.hot_col=(uint8_t)k;ui.hot_t=40;ui.force=1;
}
static void ms_arp_draw(void)
{
    unsigned t=song.sel<MS_TRACKS?song.sel:0;
    uint32_t sig=t|(ms_arp_page<<4)|((uint32_t)song.g[G_BPM]<<8)|((uint32_t)!!trk[t].p[P_MUTE]<<24);
    unsigned full=ms_arp_sig==UINT32_MAX;
    ui.force=(uint8_t)full;
    if(full)lcd_fill(0,0,240,240,T_BG);
    if(full||ms_arp_sig!=sig){cv_begin(240,24,T_BG);
        char b[16]="T1  ARP",tempo[16]="BPM ";b[1]=(char)('1'+t);fmt_int(tempo+4,song.g[G_BPM]);
        cv_text(4,4,&AF_M,b,trk[t].p[P_MUTE]?T_DIM:T_VALUE);cv_text_r(236,4,&AF_S,tempo,T_VALUE,T_BG);cv_blit(0,0);}
    for(unsigned k=0;k<4;++k){
        unsigned j=4*ms_arp_page+k,id=ms_arp_ids[j];const param_desc_t *d=&TP[id];
        int32_t x=trk[t].p[id],hi=j?d->max:14;char val[16];const char *v=val,*unit="";
        unsigned sel=j==0||j==1||j==6||j==7;
        if(j==0)v=N_AMODE[clamp(x,0,14)];
        else if(j==1)v=N_DIV[clamp(x,0,9)];
        else if(j==6)v=x?"ON":"OFF";
        else if(j==7)v=x?"PLAY":"NOTE";
        else if(j==3||j==5){fmt_int(val,(x*100+63)/127);unit="%";}
        else {fmt_int(val,x);if(j==4)unit="%";}
        int32_t ratio=hi>d->min?(x-d->min)*1000/(hi-d->min):0;
        card_bip=0;draw_engine_grid_cell(k,d->label,v,unit,T_VALUE,ratio,k==ui.hot_col&&ui.hot_t,sel,sel);
    }
    ms_footer("ARP",ms_arp_page?"FEEL":"PATTERN","",0,ms_arp_page,2);
    ms_arp_sig=sig;if(ui.hot_t)--ui.hot_t;ui.force=0;
}
