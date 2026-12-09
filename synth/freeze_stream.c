/* SPDX-License-Identifier: GPL-3.0-only */
#include "freeze_stream.h"

static uint32_t stream_crc(uint32_t c,const int16_t *p,unsigned n)
{
    for(unsigned i=0;i<n;++i) {
        uint32_t x=(uint16_t)p[i];
        for(unsigned j=0;j<2;++j) {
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
    ms_pool_stop_track(p,t);
    p->part[t].cache=0;
    p->part[t].enabled=s->was_enabled;
    s->cache[t].valid=0;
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
int ms_stream_begin(ms_stream *s,ms_pool *p,unsigned t,const ms_render_spec *spec,unsigned confirmed)
{
    if(!confirmed||s->busy||t>=MS_TRACKS||!spec||!spec->frames||
       spec->frames>UINT32_MAX/2u||!s->io.fits||!s->io.reserve||
       !s->io.save_recipe||!s->io.invalidate||!s->io.erase||!s->io.write||
       !s->io.read||!s->io.map||!s->io.commit||
       (spec->loop?(spec->loop_start>=spec->frames||spec->crossfade>65535u||
        spec->crossfade>(spec->frames-spec->loop_start-1u)/2u):
        (spec->loop_start||spec->crossfade))) return 0;
    ms_part *part=&p->part[t];
    if(!part->configured||p->bank!=part->plan.bank||p->generation!=part->plan.generation||
       !ms_plan_current(&part->plan)) return 0;
    for(unsigned i=0;i<MS_TRACKS;++i)
        if(i!=t && p->part[i].cache==&s->cache[t]) return 0;
    /* Guard all configured dependencies, including the target recipe itself.
     * A frozen slot is a legal source, but destructive self-resampling is not. */
    for(unsigned i=0;i<MS_TRACKS;++i)
        if(p->part[i].configured&&ms_recipe_uses_slot(&p->part[i].recipe,MS_PCM_SLOTS+t)) return 0;
    if(!s->io.fits(s->io.ctx,t,spec->frames)) return 0;
    s->plan=part->plan;
    if(!ms_voice_start(&s->voice,&s->plan,65536,32768)) return 0;
    s->spec=*spec;
    if(!s->io.save_recipe(s->io.ctx,t,&s->plan.recipe,&part->live,&s->spec)) return 0;
    /* From here on, the new recipe is durable. Stop before old data changes. */
    s->track=(uint8_t)t; s->was_enabled=part->enabled; s->busy=1;
    ms_pool_stop_track(p,t); part->cache=0; part->enabled=0; s->cache[t].valid=0;
    if(!s->io.invalidate(s->io.ctx,t)||!s->io.reserve(s->io.ctx,t,spec->frames)||!s->io.erase(s->io.ctx,t)) {
        ms_stream_cancel(s,p); return 0;
    }
    s->written=s->verified=0; s->crc=s->verify_crc=UINT32_MAX;
    return 1;
}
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
            unsigned sounding;
            int32_t x=ms_dry_tick(&s->plan,&s->voice.mod,osc,s->voice.gain,
                                  s->voice.count,s->voice.interaction,&sounding);
            if(s->written>=tail && r->crossfade) {
                uint32_t w=(s->written+i-tail+1u)*32768u/r->crossfade;
                x=(x*(int32_t)(32768u-w)+s->head[i]*(int32_t)w)/32768;
            }
            s->chunk[i]=(int16_t)x;
        }
        if(!s->io.write(s->io.ctx,t,s->written,s->chunk,n)) {
            ms_stream_cancel(s,p); return -1;
        }
        s->crc=stream_crc(s->crc,s->chunk,n); s->written+=n;
        return 0;
    }
    if(s->verified<r->frames) {
        unsigned n=r->frames-s->verified;
        if(n>MS_STREAM_FRAMES) n=MS_STREAM_FRAMES;
        if(!s->io.read(s->io.ctx,t,s->verified,s->chunk,n)) {
            ms_stream_cancel(s,p); return -1;
        }
        s->verify_crc=stream_crc(s->verify_crc,s->chunk,n); s->verified+=n;
        return 0;
    }
    if(s->crc!=s->verify_crc) { ms_stream_cancel(s,p); return -1; }
    const void *data=s->io.map(s->io.ctx,t);
    ms_render_record record={r->frames,r->loop_start+r->crossfade,r->loop?r->frames:0,~s->crc};
    ms_cache *c=&s->cache[t];
    *c=(ms_cache){0}; c->bank=s->plan.bank; c->generation=s->plan.generation;
    c->recipe=s->plan.recipe;
    c->sample=(ms_pcm_sample){data,record.frames,record.loop_start,record.loop_end};
    if(!ms_pcm_valid(&c->sample)||
       !s->io.commit(s->io.ctx,t,&s->plan.recipe,s->plan.generation,&record)) {
        ms_stream_cancel(s,p); return -1;
    }
    c->valid=1;
    if(!ms_pool_patch(p,t,&s->plan.recipe,c)) { ms_stream_cancel(s,p); return -1; }
    p->part[t].enabled=s->was_enabled;
    s->busy=0; return 1;
}
