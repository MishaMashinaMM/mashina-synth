/* SPDX-License-Identifier: GPL-3.0-only
 * STUDIO procedural percussion prototype. Fixed 22050 Hz, mono Q15 mix.
 * No samples, heap allocation or shared synth state. Not wired to FM1 yet.
 */
#ifndef STUDIO_DRUM22_H
#define STUDIO_DRUM22_H
#include <stdint.h>
#ifndef STUDIO_DRUM_EMBEDDED
#include <string.h>
#endif
#define SD_RATE 22050u
#define SD_VOICES 8u
#define SD_PHASE(hz) ((uint32_t)((UINT64_C(4294967296)*(hz))/SD_RATE))
enum { SD_KICK,SD_SNARE,SD_CLAP,SD_TOM,SD_CLOSED,SD_OPEN,SD_CRASH,SD_RIDE,SD_PERC };
typedef struct {
    uint32_t phase,inc,target,metal,noise,env,pitchenv,age;
    int32_t lp;
    uint8_t kind,velocity,decay,active;
} sd_voice;
typedef struct {
    sd_voice v[SD_VOICES];
    uint32_t age,steals,chokes;
} sd_kit;
static inline int32_t sd_mul(int32_t a,int32_t b){return (a*b)>>15;}
static inline int32_t sd_sine(uint32_t phase)
{
    /* Parabolic approximation to a sine, starts at zero. */
    uint32_t p=(phase+UINT32_C(0x40000000))>>15;
    int32_t x=p<65536u?(int32_t)p-32768:98303-(int32_t)p;
    int32_t a=x<0?-x:x;
    return (x*(65536-a))>>15;
}
static inline uint32_t sd_noise(uint32_t *s)
{
    uint32_t n=*s;n^=n<<13;n^=n>>17;n^=n<<5;return *s=n;
}
static inline unsigned sd_kind(unsigned note)
{
    switch(note){
    case 35:case 36:return SD_KICK;
    case 38:case 40:return SD_SNARE;
    case 39:return SD_CLAP;
    case 41:case 43:case 45:case 47:case 48:case 50:return SD_TOM;
    case 42:case 44:return SD_CLOSED;
    case 46:return SD_OPEN;
    case 49:case 52:case 55:case 57:return SD_CRASH;
    case 51:case 53:case 59:return SD_RIDE;
    default:return SD_PERC;
    }
}
static inline void sd_init(sd_kit *kit){memset(kit,0,sizeof *kit);}
static inline void sd_start(sd_voice *v,unsigned note,unsigned velocity,uint32_t age)
{
    unsigned kind=sd_kind(note);
    memset(v,0,sizeof *v);
    v->active=1;v->kind=(uint8_t)kind;
    v->velocity=(uint8_t)(velocity>127u?127u:velocity);
    v->age=age;v->noise=UINT32_C(0x9e3779b9)^v->age;
    if(!v->noise)v->noise=1;
    v->env=UINT32_C(1)<<24;
    v->pitchenv=UINT32_C(1)<<24;
    switch(kind){
    case SD_KICK:v->target=SD_PHASE(49);v->inc=SD_PHASE(155);v->decay=9;break;
    case SD_SNARE:v->target=SD_PHASE(170);v->inc=SD_PHASE(205);v->decay=8;break;
    case SD_CLAP:v->decay=8;break;
    case SD_TOM:v->target=SD_PHASE(75+(note-41)*8);v->inc=v->target+SD_PHASE(60);v->decay=9;break;
    case SD_CLOSED:v->decay=7;break;
    case SD_OPEN:v->decay=9;break;
    case SD_CRASH:v->decay=11;break;
    case SD_RIDE:v->decay=10;break;
    default:v->target=SD_PHASE(230+(note%12)*17);v->inc=v->target;v->decay=8;break;
    }
}
static inline void sd_hit(sd_kit *kit,unsigned note,unsigned velocity)
{
    if(!velocity || note>127u)return;
    unsigned kind=sd_kind(note),slot=SD_VOICES;
    if(kind==SD_CLOSED || kind==SD_OPEN){
        for(unsigned i=0;i<SD_VOICES;++i)
            if(kit->v[i].active && (kit->v[i].kind==SD_OPEN || kit->v[i].kind==SD_CLOSED)){
                /* Rapid (~2 ms) fade instead of hard choke. */
                kit->v[i].decay=3;
                ++kit->chokes;
            }
    }
    for(unsigned i=0;i<SD_VOICES;++i)if(!kit->v[i].active){slot=i;break;}
    if(slot==SD_VOICES){
        slot=0;
        for(unsigned i=1;i<SD_VOICES;++i)
            if(kit->v[i].env<kit->v[slot].env)slot=i;
        ++kit->steals;
    }
    sd_voice *v=&kit->v[slot];
    sd_start(v,note,velocity,++kit->age);
}

static inline int32_t sd_sample(sd_voice *v)
{
    int32_t env=(int32_t)(v->env>>9);
    if(env>32767)env=32767;
    int32_t noise=(int32_t)(sd_noise(&v->noise)>>16)-32768;
    v->lp+=(noise-v->lp)>>3;
    int32_t hp=noise-v->lp;
    int32_t tone=sd_sine(v->phase),s;
    v->phase+=v->inc;
    v->metal+=SD_PHASE(6143);
    if(v->inc>v->target)v->inc-=1u+((v->inc-v->target)>>7);
    switch(v->kind){
    case SD_KICK:s=(tone*3+sd_mul(noise,(int32_t)(v->pitchenv>>11)))/4;break;
    case SD_SNARE:s=(tone+hp*2)/3;break;
    case SD_CLAP:s=hp;break;
    case SD_TOM:s=(tone*3+noise)/4;break;
    case SD_CLOSED:case SD_OPEN:case SD_CRASH:case SD_RIDE:
        s=hp/2+(v->metal&0x80000000u?hp:-hp)/4;break;
    default:s=(tone+hp)/2;break;
    }
    if(s>32767)s=32767;
    if(s< -32768)s=-32768;
    v->env-=1u+(v->env>>v->decay);
    if(v->pitchenv)v->pitchenv-=1u+(v->pitchenv>>6);
    if(v->env<512u){v->active=0;v->env=0;}
    return sd_mul(sd_mul(s,env),(int32_t)v->velocity*258);
}
static inline void sd_render(sd_kit *kit,int32_t *out,unsigned n)
{
    for(unsigned j=0;j<SD_VOICES;++j){
        sd_voice *v=&kit->v[j];
        if(!v->active)continue;
        for(unsigned i=0;i<n && v->active;++i)
            out[i]+=sd_sample(v)/4;
    }
}
static inline unsigned sd_busy(const sd_kit *kit)
{
    unsigned n=0;
    for(unsigned i=0;i<SD_VOICES;++i)n+=kit->v[i].active!=0;
    return n;
}
#endif
