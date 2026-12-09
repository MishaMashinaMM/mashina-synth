/* SPDX-License-Identifier: GPL-3.0-only */
#include "freeze_stream.h"
/* Symmetric 63-tap Blackman-windowed sinc, cutoff 0.42/D of input rate.
 * Q15 unity DC gain; abs coefficient sum <65536, so int32 accumulates
 * safely even with full-scale input. Only used while generating samples. */
static const int16_t stream_fir[2][32]={
    {0,0,1,-2,-5,3,16,6,-28,-30,32,75,-6,-128,-70,158,206,-115,-378,-58,521,398,-522,-897,227,1489,580,-2058,-2440,2470,10060,13758},
    {0,0,0,-1,-5,-10,-11,-3,16,41,57,46,-3,-83,-160,-186,-115,59,286,462,464,209,-277,-837,-1204,-1087,-294,1174,3072,4967,6366,6882}
};
unsigned ms_render_rate(const ms_render_spec *r)
{ return r?ms_rate_hz(r->sample_rate):0; }
int ms_render_spec_valid(const ms_render_spec *r)
{
    if(!r||!r->frames||r->frames>UINT32_MAX/2u||r->loop>1||r->pcm8>1) return 0;
    unsigned hz=ms_render_rate(r);
    if(hz!=44100&&hz!=22050&&hz!=11025) return 0;
    return r->loop?r->loop_start<r->frames&&r->crossfade<=65535u&&
        r->crossfade<=(r->frames-r->loop_start-1u)/2u:!r->loop_start&&!r->crossfade;
}
static int32_t stream_dry(ms_stream *s,ms_pcm_voice *const *osc)
{
    unsigned sounding;
    return ms_dry_tick(&s->plan,&s->voice.mod,osc,s->voice.gain,
                       s->voice.count,s->voice.interaction,&sounding);
}
static int32_t stream_decimate(ms_stream *s,ms_pcm_voice *const *osc)
{
    if(s->decimation==1) return stream_dry(s,osc);
    /* Centered output: prime 32 source frames at the first output, then
     * advance D frames per output. Initial negative time is zero-padded;
     * lookahead compensates the 31-frame FIR group delay. */
    unsigned n=s->fir_primed?s->decimation:32u;
    s->fir_primed=1;
    while(n--) {
        s->fir[s->fir_pos]=(int16_t)stream_dry(s,osc);
        s->fir_pos=(uint8_t)((s->fir_pos+1u)&63u);
    }
    const int16_t *q=stream_fir[s->decimation==4];
    unsigned newest=(s->fir_pos+63u)&63u;
    int32_t acc=0;
    for(unsigned i=0;i<31;++i) {
        int32_t pair=(int32_t)s->fir[(newest-i)&63u]+s->fir[(newest-62u+i)&63u];
        acc+=pair*q[i];
    }
    acc+=(int32_t)s->fir[(newest-31u)&63u]*q[31];
    int32_t y=acc/32768;
    return y>32767?32767:y< -32768?-32768:y;
}

static uint32_t stream_crc(uint32_t c,const int16_t *p,unsigned n,unsigned pcm8)
{
    for(unsigned i=0;i<n;++i) {
        uint32_t x=(uint16_t)p[i];
        if(pcm8)x>>=8;
        for(unsigned j=0;j<(pcm8?1u:2u);++j) {
            c^=x&255u; x>>=8;
            for(unsigned k=0;k<8;++k) c=(c>>1)^(0xEDB88320u&(0u-(c&1u)));
        }
    }
    return c;
}
void ms_stream_init(ms_stream *s,const ms_stream_io *io)
{
    *s=(ms_stream){0};
    if(io) s->io=*io;
}
static int stream_current(ms_stream *s,ms_pool *p)
{
    if(p->bank!=s->plan.bank||p->generation!=s->plan.generation||
       !ms_plan_current(&s->plan)) return 0;
    /* Reuse the canonical field-by-field recipe comparison. */
    ms_cache key={0}; key.bank=s->plan.bank; key.generation=s->plan.generation;
    key.recipe=s->plan.recipe; key.valid=1;
    return ms_cache_matches(&key,&p->part[s->track].plan);
}
void ms_stream_cancel(ms_stream *s,ms_pool *p)
{
    if(!s->busy) return;
    unsigned t=s->track;
    if(!s->export_only) {
        ms_pool_stop_track(p,t);p->part[t].cache=0;
        p->part[t].enabled=s->was_enabled;s->cache[t].valid=0;
    }
    s->busy=0;
    /* Old validity record was removed before erase. No partial payload is
     * publishable. Best effort invalidation also covers commit failure. */
    s->io.invalidate(s->io.ctx,t);
}
void ms_stream_bank(ms_stream *s,ms_pool *p,const ms_bank *b)
{
    ms_stream_cancel(s,p);
    ms_pool_bank(p,b);
    for(unsigned i=0;i<MS_TRACKS;++i) s->cache[i].valid=0;
}
static int stream_begin_mode(ms_stream *s,ms_pool *p,unsigned t,const ms_render_spec *spec,unsigned confirmed,unsigned export_only)
{
    if(!confirmed||s->busy||t>=MS_TRACKS||!ms_render_spec_valid(spec)||
       !s->io.fits||!s->io.reserve||(!export_only&&!s->io.save_recipe)||!s->io.invalidate||
       !s->io.erase||!s->io.write||!s->io.read||!s->io.map||!s->io.commit) return 0;
    ms_part *part=&p->part[t];
    if(!part->configured||p->bank!=part->plan.bank||p->generation!=part->plan.generation||
       !ms_plan_current(&part->plan)) return 0;
    if(!export_only)for(unsigned i=0;i<MS_TRACKS;++i)
        if(i!=t && p->part[i].cache==&s->cache[t]) return 0;
    if(export_only&&(part->direct_slot<MS_SAMPLE_SLOTS||!part->plan.count))return 0;
    /* The storage adapter checks the actual destination, not the track ID. */
    if(!s->io.fits(s->io.ctx,t,spec->frames)) return 0;
    s->plan=part->plan;
    if(!ms_voice_start(&s->voice,&s->plan,65536,32768)) return 0;
    s->spec=*spec;
    if(!export_only&&!s->io.save_recipe(s->io.ctx,t,&s->plan.recipe,&part->live,&s->spec)) return 0;
    /* A freeze attaches to its PATCH. An independent sample export does not. */
    s->track=(uint8_t)t; s->was_enabled=part->enabled; s->busy=1;s->export_only=(uint8_t)export_only;
    if(!export_only){ms_pool_stop_track(p,t);part->cache=0;part->enabled=0;s->cache[t].valid=0;}
    if(!s->io.invalidate(s->io.ctx,t)||!s->io.reserve(s->io.ctx,t,spec->frames)||!s->io.erase(s->io.ctx,t)) {
        ms_stream_cancel(s,p); return 0;
    }
    s->written=s->verified=0; s->crc=s->verify_crc=UINT32_MAX;
    s->decimation=(uint8_t)(MS_AUDIO_RATE/ms_render_rate(spec));
    for(unsigned i=0;i<64;++i)s->fir[i]=0;
    s->fir_pos=s->fir_primed=0;
    return 1;
}
int ms_stream_begin(ms_stream *s,ms_pool *p,unsigned t,const ms_render_spec *spec,unsigned confirmed)
{return stream_begin_mode(s,p,t,spec,confirmed,0);}
int ms_stream_begin_export(ms_stream *s,ms_pool *p,unsigned t,const ms_render_spec *spec,unsigned confirmed)
{return stream_begin_mode(s,p,t,spec,confirmed,1);}
int ms_stream_step(ms_stream *s,ms_pool *p)
{
    if(!s->busy) return -1;
    if(!stream_current(s,p)) { ms_stream_cancel(s,p); return -1; }
    unsigned t=s->track;
    const ms_render_spec *r=&s->spec;
    if(s->written<r->frames) {
        unsigned n=r->frames-s->written;
        if(n>MS_STREAM_FRAMES) n=MS_STREAM_FRAMES;
        uint32_t tail=r->frames-r->crossfade;
        /* Split at tail boundary so the entire head of the blend is already
         * stored before it is read. Never rewrite already programmed PCM. */
        if(s->written<tail && n>tail-s->written) n=tail-s->written;
        if(s->written>=tail && r->crossfade &&
           !s->io.read(s->io.ctx,t,r->loop_start+s->written-tail,s->head,n)) {
            ms_stream_cancel(s,p); return -1;
        }
        ms_pcm_voice *osc[MS_PCM_OSCS];
        for(unsigned i=0;i<s->voice.count;++i) osc[i]=&s->voice.osc[i];
        for(unsigned i=0;i<n;++i) {
            int32_t x=stream_decimate(s,osc);
            if(s->written>=tail && r->crossfade) {
                uint32_t w=(s->written+i-tail+1u)*32768u/r->crossfade;
                x=(x*(int32_t)(32768u-w)+s->head[i]*(int32_t)w)/32768;
            }
            if(r->pcm8){int32_t q=x<0?-((-x+128)/256):(x+128)/256;if(q>127)q=127;if(q< -128)q=-128;x=q*256;}
            s->chunk[i]=(int16_t)x;
        }
        if(!s->io.write(s->io.ctx,t,s->written,s->chunk,n)) {
            ms_stream_cancel(s,p); return -1;
        }
        s->crc=stream_crc(s->crc,s->chunk,n,r->pcm8); s->written+=n;
        return 0;
    }
    if(s->verified<r->frames) {
        unsigned n=r->frames-s->verified;
        if(n>MS_STREAM_FRAMES) n=MS_STREAM_FRAMES;
        if(!s->io.read(s->io.ctx,t,s->verified,s->chunk,n)) {
            ms_stream_cancel(s,p); return -1;
        }
        s->verify_crc=stream_crc(s->verify_crc,s->chunk,n,r->pcm8); s->verified+=n;
        return 0;
    }
    if(s->crc!=s->verify_crc) { ms_stream_cancel(s,p); return -1; }
    const void *data=s->io.map(s->io.ctx,t);
    ms_render_record record={r->frames,r->loop_start+r->crossfade,r->loop?r->frames:0,~s->crc,(uint16_t)ms_render_rate(r),r->pcm8};
    if(s->export_only) {
        const ms_pcm_sample a={data,record.frames,record.loop_start,record.loop_end,record.pcm8};
        if(!ms_pcm_valid(&a)||!s->io.commit(s->io.ctx,t,&s->plan.recipe,s->plan.generation,&record)) {
            ms_stream_cancel(s,p);return -1;
        }
        s->busy=0;return 1;
    }
    ms_cache *c=&s->cache[t];
    *c=(ms_cache){0}; c->bank=s->plan.bank; c->generation=s->plan.generation;
    c->recipe=s->plan.recipe;c->sample_rate=record.sample_rate;
    c->sample=(ms_pcm_sample){data,record.frames,record.loop_start,record.loop_end,record.pcm8};
    if(!ms_pcm_valid(&c->sample)||
       !s->io.commit(s->io.ctx,t,&s->plan.recipe,s->plan.generation,&record)) {
        ms_stream_cancel(s,p); return -1;
    }
    c->valid=1;
    if(!ms_pool_patch(p,t,&s->plan.recipe,c)) { ms_stream_cancel(s,p); return -1; }
    p->part[t].enabled=s->was_enabled;
    s->busy=0; return 1;
}
