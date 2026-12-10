/* SPDX-License-Identifier: GPL-3.0-only */
/* SEQ is a read-only catalog view. Preview uses its own PCM reader;
 * neither selection nor audition modifies the working project. */
enum { SB_ALL,SB_USED,SB_UNUSED,SB_USE };
enum { SB_SLOT,SB_NAME,SB_SIZE,SB_USAGE };
static uint8_t ms_samples_open,ms_samples_page,ms_samples_filter,ms_samples_sort,ms_samples_exact=1;
static uint8_t ms_samples_selected=MS_NONE,ms_samples_list[64],ms_samples_use[64],ms_samples_count,ms_samples_cursor;
static uint32_t ms_samples_sig=UINT32_MAX,ms_samples_data_sig=UINT32_MAX;
static uint8_t ms_samples_view=255;
static uint32_t ms_samples_rows[8],ms_samples_header,ms_samples_filters,ms_samples_detail,ms_samples_hint;
static unsigned ms_samples_usage(unsigned k)
{
    unsigned n=0;
    for(unsigned t=0;t<MS_TRACKS;++t){
        const ms_part *p=&ms_fm1_pool.part[t];
        n+=p->direct_slot==k;
        if(p->configured)for(unsigned o=0;o<4;++o)n+=p->recipe.osc[o].enabled&&p->recipe.osc[o].slot==k;
    }
    return n;
}
static int ms_samples_name_cmp(const char *a,const char *b)
{
    while(*a&&*b){unsigned x=(uint8_t)*a++,y=(uint8_t)*b++;if(x>='a'&&x<='z')x-=32;if(y>='a'&&y<='z')y-=32;if(x!=y)return x<y?-1:1;}
    return *a?1:*b?-1:0;
}
static int ms_samples_before(unsigned a,unsigned b)
{
    int d=0;
    if(ms_samples_sort==SB_NAME)d=ms_samples_name_cmp(ms_demo_catalog.name[a],ms_demo_catalog.name[b]);
    else if(ms_samples_sort==SB_SIZE){unsigned x=ms_pcm_bytes(&ms_demo_catalog.bank.slot[a]),y=ms_pcm_bytes(&ms_demo_catalog.bank.slot[b]);d=x==y?0:x>y?-1:1;}
    else if(ms_samples_sort==SB_USAGE)d=(int)ms_samples_use[b]-(int)ms_samples_use[a];
    return d?d<0:a<b;
}
static void ms_samples_refresh(void)
{
    uint32_t sig=ms_samples_filter|(ms_samples_sort<<3)|(ms_samples_exact<<6);
    for(unsigned k=0;k<64;++k){
        const ms_pcm_sample *a=&ms_demo_catalog.bank.slot[k];
        ms_samples_use[k]=(uint8_t)ms_samples_usage(k);
        sig=sig*31u+a->frames;sig=sig*31u+a->pcm8;sig=sig*31u+ms_samples_use[k];
        sig=sig*31u+a->loop_start;sig=sig*31u+a->loop_end;
        sig=sig*31u+ms_demo_catalog.bank.sample_rate[k];
        for(unsigned j=0;j<MS_SAMPLE_NAME;++j)sig=sig*31u+(uint8_t)ms_demo_catalog.name[k][j];
    }
    if(sig==ms_samples_data_sig)return;
    ms_samples_data_sig=sig;ms_samples_count=0;
    for(unsigned k=0;k<64;++k){
        unsigned n=ms_samples_use[k];
        if(!ms_pcm_valid(&ms_demo_catalog.bank.slot[k])||
           (ms_samples_filter==SB_USED&&!n)||(ms_samples_filter==SB_UNUSED&&n)||
           (ms_samples_filter==SB_USE&&n!=ms_samples_exact))continue;
        unsigned i=ms_samples_count++;
        while(i&&ms_samples_before(k,ms_samples_list[i-1])){ms_samples_list[i]=ms_samples_list[i-1];--i;}
        ms_samples_list[i]=(uint8_t)k;
    }
    unsigned i=0;while(i<ms_samples_count&&ms_samples_list[i]!=ms_samples_selected)++i;
    if(i==ms_samples_count)i=0;
    ms_samples_cursor=(uint8_t)i;ms_samples_selected=ms_samples_count?ms_samples_list[i]:MS_NONE;
    ms_samples_sig=UINT32_MAX;
}
static void ms_samples_preview(void)
{
    unsigned k=ms_samples_selected;if(k>=64)return;
    const ms_pcm_sample *a=&ms_demo_catalog.bank.slot[k];unsigned hz=ms_demo_catalog.bank.sample_rate[k];
    if(!ms_pcm_valid(a)||!ms_rate_valid(hz)||ms_sample_changing)return;
    uint32_t irq=irq_save();ms_audition_stop();
    uint32_t step=(uint32_t)(((uint64_t)hz<<16)/FS);
    if(ms_pcm_start(&ms_audition,a,step?step:1))ms_audition_remaining=a->loop_end?FS*2u:(uint32_t)(((uint64_t)a->frames*FS+hz-1)/hz);
    irq_restore(irq);ms_samples_sig=UINT32_MAX;
}
static void ms_samples_stop(void){uint32_t irq=irq_save();ms_audition_stop();irq_restore(irq);ms_samples_sig=UINT32_MAX;}
static int ms_samples_panel(uint32_t pressed)
{
    if(!ms_fm1_ready)return 0;
    unsigned seq=1u<<panel.btn[B_SEQ],dn=1u<<panel.btn[B_OCTDN],up=1u<<panel.btn[B_OCTUP];
    if(!ms_samples_open){
        if(!(pressed&seq)||ui.menu||ui.layer||dlg_on()||name_on()||cm_ui_open||mac_latch)return 0;
        ms_save_cancel();song.grid=0;ms_samples_open=1;ms_samples_view=255;ms_samples_data_sig=UINT32_MAX;ms_samples_sig=UINT32_MAX;ui.force=1;ms_samples_refresh();return 1;
    }
    if(pressed&~(seq|dn|up)){ms_samples_stop();ms_samples_open=0;ms_ui_return_redraw();return 0;}
    if(pressed&seq){ms_samples_stop();ms_samples_open=0;ms_ui_return_redraw();return 1;}
    unsigned oct=oct_taps(pressed,1);
    ms_samples_refresh();int32_t s=panel_enc(EN_SELECT);
    if(s){ms_samples_page=(uint8_t)clamp((int32_t)ms_samples_page+s,0,1);ms_samples_sig=UINT32_MAX;}
    s=panel_enc(EN_PRESET);if(s&&ms_samples_count){
        ms_samples_stop();ms_samples_cursor=(uint8_t)clamp((int32_t)ms_samples_cursor+s,0,ms_samples_count-1);
        ms_samples_selected=ms_samples_list[ms_samples_cursor];ms_samples_sig=UINT32_MAX;
    }
    panel_enc(EN_ALGO);
    for(unsigned k=0;k<4;++k)if((s=panel_enc(EN_K1+k))&&!ms_samples_page){
        if(k==0)ms_samples_filter=(uint8_t)clamp((int32_t)ms_samples_filter+s,0,3);
        else if(k==1)ms_samples_sort=(uint8_t)clamp((int32_t)ms_samples_sort+s,0,3);
        else if(k==2&&ms_samples_filter==SB_USE)ms_samples_exact=(uint8_t)clamp((int32_t)ms_samples_exact+s,1,20);
        else continue;
        ms_samples_stop();ms_samples_data_sig=UINT32_MAX;ms_samples_refresh();
    }
    if(oct&1)ms_samples_stop();else if(oct&2)ms_samples_preview();
    return 1;
}
static void ms_samples_slot_text(char *b,unsigned k)
{b[0]='S';b[1]=(char)('0'+(k+1)/10);b[2]=(char)('0'+(k+1)%10);b[3]=0;}
static void ms_samples_append(char *b,unsigned cap,const char *s)
{unsigned n=str_len(b);if(n<cap)str_cpy(b+n,s,cap-n);}
static void ms_samples_labelnum(unsigned x,unsigned y,const char *label,uint32_t n,const char *suffix)
{
    char b[24];fmt_int(b,n);ms_samples_append(b,sizeof b,suffix);
    cv_text(x,y,&AF_X,label,T_DIM);cv_text(x,y+11,&AF_S,b,T_VALUE);
}
static void ms_samples_draw(void)
{
    ms_samples_refresh();
    unsigned k=ms_samples_selected;
    uint32_t sig=ms_samples_data_sig*31u+ms_samples_page;sig=sig*31u+k;sig=sig*31u+!!ms_audition.active;
    if(sig==ms_samples_sig&&!ui.force)return;
    unsigned view=ms_samples_page+(ms_samples_page&&k>=64?2u:0u),full=ms_samples_view!=view;
    ms_samples_view=(uint8_t)view;ms_samples_sig=sig;
    if(full)lcd_fill(0,0,240,240,T_BG);ui.force=(uint8_t)full;
    char b[32];unsigned used=0,pop=0;
    for(unsigned i=0;i<64;++i){used+=ms_demo_catalog.space.track[i].count;pop+=ms_demo_catalog.bank.slot[i].data!=0;}
    unsigned cap=ms_demo_catalog.space.sectors;
    uint32_t hs=used*67u+pop;
    if(full||hs!=ms_samples_header){ms_samples_header=hs;
    cv_begin(240,34,T_BG);
    cv_text(4,1,&AF_M,"SAMPLE POOL",T_VALUE);
    fmt_int(b,pop);ms_samples_append(b,sizeof b,"/64");cv_text_r(196,2,&AF_S,b,T_VALUE,T_BG);
    fmt_int(b,used*ms_demo_catalog.space.sector_bytes/1024u);ms_samples_append(b,sizeof b," / ");fmt_int(b+str_len(b),cap*ms_demo_catalog.space.sector_bytes/1024u);ms_samples_append(b,sizeof b," KiB");
    cv_text(4,20,&AF_X,b,T_TEXT);fmt_int(b,(cap-used)*ms_demo_catalog.space.sector_bytes/1024u);ms_samples_append(b,sizeof b," KiB FREE");
    cv_text_r(196,20,&AF_X,b,T_VALUE,T_BG);
    cv_rect(4,31,232,3,RGB(58,58,58));if(cap)cv_rect(4,31,232u*used/cap,3,T_VALUE);cv_blit(0,0);}
    if(!ms_samples_page){
        static const char *const filter[]={"ALL","USED","UNUSED","USE"},*const sort[]={"SLOT","NAME","SIZE","USAGE"};
        uint32_t fs=ms_samples_filter|(ms_samples_sort<<3)|(ms_samples_exact<<6);
        if(full||fs!=ms_samples_filters){ms_samples_filters=fs;
        cv_begin(240,28,T_BG);cv_text(4,0,&AF_X,"K1",T_DIM);cv_text(19,0,&AF_X,filter[ms_samples_filter],T_VALUE);
        if(ms_samples_filter==SB_USE){fmt_int(b,ms_samples_exact);cv_text(63,0,&AF_X,"K3",T_DIM);cv_text(78,0,&AF_X,b,T_VALUE);}
        cv_text(135,0,&AF_X,"K2",T_DIM);cv_text(150,0,&AF_X,sort[ms_samples_sort],T_VALUE);
        cv_text(4,16,&AF_X,"SLOT",T_DIM);cv_text(39,16,&AF_X,"NAME",T_DIM);cv_text_r(198,16,&AF_X,"BYTES",T_DIM,T_BG);cv_text_r(236,16,&AF_X,"USE",T_DIM,T_BG);cv_blit(0,34);}
        unsigned first=(ms_samples_cursor/8)*8;
        for(unsigned r=0;r<8;++r){
            unsigned i=first+r,selected=i==ms_samples_cursor&&i<ms_samples_count;
            uint16_t bg=selected?T_VALUE:(r&1)?RGB(28,28,28):RGB(37,37,37),ink=selected?T_INK:T_TEXT;
            uint32_t rs=selected+1u;
            if(i<ms_samples_count){unsigned j=ms_samples_list[i];rs=str_hash(rs*31u+j,ms_demo_catalog.name[j]);rs=(rs^ms_pcm_bytes(&ms_demo_catalog.bank.slot[j]))*16777619u;rs=rs*31u+ms_samples_use[j];}
            else rs=rs*31u+(i==0);
            if(!full&&ms_samples_rows[r]==rs)continue;ms_samples_rows[r]=rs;
            cv_begin(240,18,bg);
            if(i<ms_samples_count){unsigned j=ms_samples_list[i];ms_samples_slot_text(b,j);cv_text(4,3,&AF_S,b,ink);
                cv_text_in(39,3,109,&AF_X,ms_demo_catalog.name[j],ink,bg);fmt_int(b,ms_pcm_bytes(&ms_demo_catalog.bank.slot[j]));
                cv_text_r(198,3,&AF_S,b,ink,bg);fmt_int(b,ms_samples_use[j]);cv_text_r(236,3,&AF_S,b,ink,bg);}
            else if(!i)cv_text_in(0,3,240,&AF_S,"NO MATCHING SAMPLES",T_DIM,bg);
            cv_blit(0,62+r*18);
        }
    }else if(k<64&&(full||ms_samples_detail!=ms_samples_data_sig*67u+k)){
        ms_samples_detail=ms_samples_data_sig*67u+k;
        const ms_pcm_sample *a=&ms_demo_catalog.bank.slot[k];unsigned hz=ms_demo_catalog.bank.sample_rate[k];
        cv_begin(240,68,T_BG);ms_samples_slot_text(b,k);ms_samples_append(b,sizeof b,"  ");ms_samples_append(b,sizeof b,ms_demo_catalog.name[k]);
        cv_text_in(4,0,232,&AF_S,b,T_VALUE,T_BG);
        cv_rect(4,16,232,48,RGB(36,36,36));cv_line(4,40,235,40,T_DIM);
        for(unsigned x=0;x<230;++x){
            uint32_t lo=(uint32_t)((uint64_t)x*a->frames/230),hi=(uint32_t)((uint64_t)(x+1)*a->frames/230);
            if(hi<=lo)hi=lo+1;if(hi>a->frames)hi=a->frames;
            int32_t mn=32767,mx=-32768;
            /* Bound preview work to 32 evenly spaced samples per column. */
            uint32_t step=(hi-lo+31)/32;if(!step)step=1;
            for(uint32_t i=lo;i<hi;i+=step){int32_t v=ms_pcm_at(a,i);if(v<mn)mn=v;if(v>mx)mx=v;}
            cv_line(5+x,40-mx*22/32768,5+x,40-mn*22/32768,T_VALUE);
        }
        if(a->loop_end){cv_rect(4+231u*a->loop_start/a->frames,16,1,48,T_TEXT);cv_rect(4+231u*a->loop_end/a->frames,16,1,48,T_TEXT);}
        cv_blit(0,34);
        cv_begin(240,53,T_BG);
        ms_samples_labelnum(4,0,"RATE",hz," Hz");ms_samples_labelnum(124,0,"DURATION",hz?(a->frames*1000u+hz/2)/hz:0," ms");
        ms_samples_labelnum(4,26,"DATA BYTES",ms_pcm_bytes(a),"");ms_samples_labelnum(124,26,"ALLOCATED BYTES",ms_demo_catalog.space.track[k].count*ms_demo_catalog.space.sector_bytes,"");
        cv_blit(0,102);
        cv_begin(240,51,T_BG);cv_text(4,0,&AF_X,a->pcm8?(a->loop_end?"PCM8 MONO / LOOP":"PCM8 MONO / ONE SHOT"):(a->loop_end?"PCM16 MONO / LOOP":"PCM16 MONO / ONE SHOT"),T_DIM);
        cv_text_r(236,0,&AF_X,"* SUSPENDED",T_DIM,T_BG);
        for(unsigned t=0;t<4;++t){const ms_part *p=&ms_fm1_pool.part[t];char line[40]="T1 ";line[1]=(char)('1'+t);
            unsigned n=0;
            for(unsigned o=0;o<4;++o)if(p->configured&&p->recipe.osc[o].enabled&&p->recipe.osc[o].slot==k){
                char part[9]="O1:P ";part[1]=(char)('1'+o);
                part[3]=p->recipe.wave[o].mode==MS_MODE_TABLE?'T':p->recipe.wave[o].mode==MS_MODE_GRAIN?'G':'P';
                if((p->plan.missing_mask|p->plan.mismatch_mask)&(1u<<o)){part[4]='*';part[5]=' ';part[6]=0;}
                ms_samples_append(line,sizeof line,part);++n;
            }
            if(p->direct_slot==k){ms_samples_append(line,sizeof line,"DIRECT");++n;}
            if(!n)ms_samples_append(line,sizeof line,"-");
            cv_text_in(4,11+t*10,232,&AF_X,line,n?T_VALUE:T_DIM,T_BG);
        }cv_blit(0,155);
    }else if(k>=64&&full){cv_begin(240,40,T_BG);cv_text_in(0,8,240,&AF_S,"NO SAMPLE SELECTED",T_DIM,T_BG);cv_blit(0,80);}
    if(full||ms_samples_hint!=!!ms_audition.active){ms_samples_hint=!!ms_audition.active;
    cv_begin(240,16,T_BG);cv_text(4,1,&AF_X,ms_audition.active?"OCT- STOP":"OCT+ AUDITION",T_VALUE);
    cv_text_r(236,1,&AF_X,"PRESET: SAMPLE",T_DIM,T_BG);cv_blit(0,206);}
    ms_footer("SEQ",ms_samples_page?"DETAILS":"SAMPLES","",0,ms_samples_page,2);ui.force=0;
}
