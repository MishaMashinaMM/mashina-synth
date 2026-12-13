/* SPDX-License-Identifier: GPL-3.0-only
 * Adapter: use inherited voice allocation, governor, fade/panic and mixer.
 * No separate sd_kit allocation. All per-hit state fits existing ph/s words.
 * STUDIO uses reserved legacy engine slot 14 only in disposable builds.
 */
#define STUDIO_DRUM_EMBEDDED
#include "drum22.h"
#undef STUDIO_DRUM_EMBEDDED
#define STUDIO_DRUM_ID 14u

static void studio_drum_store(voice_t *v,const sd_voice *d)
{
    v->ph[0]=d->phase;v->ph[1]=d->inc;v->ph[2]=d->target;
    v->s[0]=(int32_t)d->metal;v->s[1]=(int32_t)d->noise;
    v->s[2]=(int32_t)d->env;v->s[3]=(int32_t)d->pitchenv;
    v->s[4]=d->lp;v->s[5]=(int32_t)(d->kind | ((unsigned)d->decay<<8));
}
static sd_voice studio_drum_load(const voice_t *v)
{
    sd_voice d={0};
    d.phase=v->ph[0];d.inc=v->ph[1];d.target=v->ph[2];
    d.metal=(uint32_t)v->s[0];d.noise=(uint32_t)v->s[1];
    d.env=(uint32_t)v->s[2];d.pitchenv=(uint32_t)v->s[3];
    d.lp=v->s[4];d.kind=(uint8_t)v->s[5];
    d.decay=(uint8_t)((uint32_t)v->s[5]>>8);
    d.velocity=v->vel;d.active=v->active && d.env!=0;d.age=v->age;
    return d;
}
static void studio_drum_note_on(track_t *t,voice_t *v)
{
    sd_voice d;
    sd_start(&d,v->note,v->vel,v->age);
    if(d.kind==SD_OPEN || d.kind==SD_CLOSED){
        for(unsigned i=0;i<NVOICE;++i){
            voice_t *old=&t->v[i];
            unsigned kind=(uint8_t)old->s[5];
            if(old!=v && old->active && (kind==SD_OPEN || kind==SD_CLOSED))
                old->s[5]=(int32_t)(kind | (3u<<8));
        }
    }
    studio_drum_store(v,&d);
    /* One-shot; note off does not terminate the internal decay. The common
     * envelope exists solely to apply emergency voice fade/track gain. */
    v->env=1<<24;v->env_out=32767;v->stage=2;v->gate=0;
}
static int studio_drum_done(track_t *t,voice_t *v)
{
    (void)t;
    return v->s[2]==0;
}
static void studio_drum_render(track_t *t,voice_t *v,int32_t *out,
                               uint32_t n,const vmod_t *m)
{
    (void)t;
    sd_voice d=studio_drum_load(v);
    for(unsigned i=0;i<n && d.active;++i)
        out[i]+=voice_amp(sd_sample(&d),m,i);
    studio_drum_store(v,&d);
    if(!d.active){
        v->active=v->gate=v->stage=0;
        v->env=v->env_out=0;
    }
}
static const preset_t STUDIO_DRUM_PRESETS[]={
    {.name="STUDIO KIT",.env={0,0,127,0},.mono=TAG(DRUM)}
};
static const engine_t ENG_STUDIO_DRUM={
    .name="DRUM",
    .page_title={"KIT","KIT"},
    .edit={
        {"-",F_INT,0,0,0,0,0},{"-",F_INT,0,0,0,0,0},
        {"-",F_INT,0,0,0,0,0},{"-",F_INT,0,0,0,0,0},
        {"-",F_INT,0,0,0,0,0},{"-",F_INT,0,0,0,0,0},
        {"-",F_INT,0,0,0,0,0},{"-",F_INT,0,0,0,0,0}
    },
    .presets=STUDIO_DRUM_PRESETS,.npresets=1,
    .knob={P_E0,P_E1,P_E2,P_E3},
    /* 'sampled' only selects fresh phase/state on retrigger in legacy
     * voice_start; this oscillator contains no PCM sample data. */
    .oneshot=1,.sampled=1,.ownenv=1,
    .note_on=studio_drum_note_on,.render=studio_drum_render,
    .done=studio_drum_done
};
