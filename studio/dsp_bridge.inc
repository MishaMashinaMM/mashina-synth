/* SPDX-License-Identifier: GPL-3.0-only
 * Appended to an isolated inherited host DSP translation unit by the
 * emulator builder. Uses the same 22k ANALOG, drum adapter, weighted
 * allocator, mixer and 44.1k interpolation as studio_combined_probe.
 * No device HAL. Exact patch identity is still prototype-only.
 */
#include "../studio/output_rate.inc"
#define SB_PRESETS 8u
#define SB_PARAMS 18u
typedef struct {uint8_t wave,mix,noise,cut,res,atk,dec,sus,rel;int8_t det,interval;} sb_patch;
static const sb_patch sb_bank[SB_PRESETS]={
    {0,18,0,66,22,0,35,92,24,6,0},
    {2,0,0,127,0,14,36,105,44,0,0},
    {1,32,0,105,12,0,28,112,20,8,0},
    {0,48,4,79,12,55,55,100,75,9,0},
    {3,0,0,127,0,0,40,0,30,0,0},
    {4,24,0,92,18,2,48,95,35,7,12},
    {0,55,12,45,50,0,35,65,18,5,-12},
    {2,12,24,94,0,3,54,66,40,0,12}
};
static const uint16_t sb_ids[SB_PARAMS]={
    P_E0,P_E1,P_E2,P_E3,P_E4,P_E5,P_E7,P_ATK,P_DEC,P_SUS,P_REL,
    P_LRATE,P_LD_PIT,P_LD_FLT,P_DIST,P_CHOR,P_DLY,P_REV
};
static const int16_t sb_lo[SB_PARAMS]={0,0,0,0,0,0,-36,0,0,0,0,0,-64,-64,0,0,0,0};
static const int16_t sb_hi[SB_PARAMS]={4,127,127,127,127,127,36,127,127,127,127,127,63,63,127,127,127,127};
static studio_output_state sb_state;
static int32_t sb_pcm[2*STUDIO_OUTPUT_FRAMES];
static uint8_t sb_gate[6][128]; /* number of logical owners of pitch */
static unsigned sb_count(void){
    unsigned t,i,n=0;for(t=0;t<6;t++)for(i=0;i<NVOICE;i++)n+=trk[t].v[i].active&&trk[t].v[i].stage!=4u;
    return n;
}
int studio_dsp_preset(int t,int pi){
    track_t *q;const sb_patch *p;unsigned i;
    if(t<0||t>=6||pi<0||pi>=128)return -1;
    q=&trk[t];if(t==5){if(pi)return -1;return 0;}
    if(pi>=SB_PRESETS)return -1;
    p=&sb_bank[pi];
    for(i=0;i<NVOICE;i++)if(q->v[i].active){q->v[i].gate=0;q->v[i].stage=3;}
    memset(sb_gate[t],0,sizeof sb_gate[t]);
    q->preset=(uint8_t)pi;
    q->p[P_E0]=p->wave;q->p[P_E1]=p->det;q->p[P_E2]=p->mix;q->p[P_E3]=p->noise;
    q->p[P_E4]=p->cut;q->p[P_E5]=p->res;q->p[P_E6]=0;q->p[P_E7]=p->interval;
    q->p[P_ATK]=p->atk;q->p[P_DEC]=p->dec;q->p[P_SUS]=p->sus;q->p[P_REL]=p->rel;
    q->p[P_ED_FLT]=q->p[P_ED_PIT]=0;q->p[P_LD_PIT]=q->p[P_LD_FLT]=0;
    for(i=0;i<4;i++)q->p[P_DIST+i]=0;
    return 0;
}
int studio_dsp_init(void){
    unsigned t,i;
    studio_lean_enabled=1;studio_table_enabled=0;studio_filter_mode=1;
    host_tracks_init();mc_host=1;gov_cap=32;
    for(t=0;t<6;t++){
        track_t *q=&trk[t];
        host_preset(q,t==5?STUDIO_DRUM_ID:0,0);
        q->p[P_VOICE]=V_POLY;q->p[P_AMODE]=q->p[P_MORPH]=q->p[P_FTYPE]=0;
        q->p[P_LEVEL]=100;q->p[P_PAN]=0;q->p[P_MUTE]=0;
        for(i=0;i<4;i++)q->p[P_DIST+i]=0;
        if(t<5)studio_dsp_preset((int)t,(int)t);
    }
    memset(sb_gate,0,sizeof sb_gate);memset(&sb_state,0,sizeof sb_state);
    return voice_cap()==32?0:-1;
}
int studio_dsp_set(int t,int p,int value){
    if(t<0||t>=6||p<0||p>=SB_PARAMS||value<sb_lo[p]||value>sb_hi[p]||(t==5&&p<14))return -1;
    trk[t].p[sb_ids[p]]=(int16_t)value;return 0;
}
int studio_dsp_get(int t,int p){
    if(t<0||t>=6||p<0||p>=SB_PARAMS)return 0;
    return trk[t].p[sb_ids[p]];
}
int studio_dsp_mix(int t,int volume,int pan,int mute){
    if(t<0||t>=6||volume<0||volume>127||pan<0||pan>127)return -1;
    trk[t].p[P_LEVEL]=(int16_t)volume;trk[t].p[P_PAN]=(int16_t)(pan-64);
    trk[t].p[P_MUTE]=(int16_t)!!mute;return 0;
}
void studio_dsp_note(int t,int p,int v){
    if(t<0||t>=6||p<0||p>=128||v<0||v>127)return;
    if(v){
        if(sb_gate[t][p]<255)sb_gate[t][p]++;
        trk_note_on(&trk[t],(unsigned)p,(unsigned)v);
    }else if(sb_gate[t][p]&&!--sb_gate[t][p])trk_note_off(&trk[t],(unsigned)p);
}
void studio_dsp_panic(void){memset(sb_gate,0,sizeof sb_gate);panic_all_req=1;}
uint32_t studio_dsp_render(void){
    studio_output_block(&sb_state,sb_pcm);return (uint32_t)(uintptr_t)sb_pcm;
}
int studio_dsp_frames(void){return STUDIO_OUTPUT_FRAMES;}
int studio_dsp_voices(void){return (int)sb_count();}
int studio_dsp_steals(void){return (int)voice_kills;}
