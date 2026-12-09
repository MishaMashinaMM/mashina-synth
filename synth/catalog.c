/* SPDX-License-Identifier: GPL-3.0-only */
#include "catalog.h"
static int catalog_overlap(const void *a,size_t an,const void *b,size_t bn)
{
    uintptr_t x=(uintptr_t)a,y=(uintptr_t)b;
    return an&&bn&&(x<=y?y-x<an:x-y<bn);
}
int ms_catalog_init(ms_catalog *c,uint32_t sectors,uint32_t bytes,uint64_t gen)
{
    if(!c||!gen) return 0;
    *c=(ms_catalog){0};c->bank.generation=gen;
    return ms_space_init(&c->space,sectors,bytes);
}
static int catalog_locked(const ms_catalog *c,const ms_pool *p,const ms_stream *s,unsigned k)
{
    if(!p||p->bank!=&c->bank||p->generation!=c->bank.generation||!s||s->busy) return 1;
    const ms_pcm_sample *a=&c->bank.slot[k];
    for(unsigned t=0;t<MS_TRACKS;++t) {
        const ms_part *part=&p->part[t];
        if(part->configured&&ms_recipe_uses_slot(&part->recipe,k)) return 1;
        const ms_cache *cache=part->cache;
        if(cache&&cache->valid&&catalog_overlap(a->data,(size_t)a->frames*2u,
            cache->sample.data,(size_t)cache->sample.frames*2u)) return 1;
    }
    return 0;
}
unsigned ms_catalog_preflight(const ms_catalog *c,const ms_pool *p,const ms_stream *s,unsigned k,uint32_t frames,ms_space_info *info)
{
    if(!c||k>=MS_SAMPLE_SLOTS||!frames||frames>UINT32_MAX/2u||!info) return MS_SPACE_BAD;
    unsigned rc=ms_space_plan(&c->space,k,frames*2u,info);
    if(rc==MS_SPACE_OK&&catalog_locked(c,p,s,k)) {info->status=MS_CATALOG_IN_USE;return MS_CATALOG_IN_USE;}
    return rc;
}
int ms_catalog_invalidate(ms_catalog *c,const ms_pool *p,const ms_stream *s,unsigned k)
{
    if(!c||k>=MS_SAMPLE_SLOTS||catalog_locked(c,p,s,k)) return 0;
    if(!ms_space_release(&c->space,k)) return 0;
    c->bank.slot[k]=(ms_pcm_sample){0};
    return 1;
}
int ms_catalog_publish(ms_catalog *c,unsigned k,ms_extent e,const ms_pcm_sample *a)
{
    if(!c||k>=MS_SAMPLE_SLOTS||c->bank.slot[k].data||!ms_pcm_valid(a)||
       !e.count||!c->space.sector_bytes||e.count>UINT32_MAX/c->space.sector_bytes||
       (uint64_t)a->frames*2u>(uint64_t)e.count*c->space.sector_bytes) return 0;
    /* No alternate alias is stored in a second slot. */
    for(unsigned i=0;i<MS_SAMPLE_SLOTS;++i) if(i!=k) {
        const ms_pcm_sample *b=&c->bank.slot[i];
        if(catalog_overlap(a->data,(size_t)a->frames*2u,b->data,(size_t)b->frames*2u)) return 0;
    }
    if(c->space.track[k].count&&(c->space.track[k].first!=e.first||c->space.track[k].count!=e.count)) return 0;
    if(!ms_space_restore(&c->space,k,e)) return 0;
    c->bank.slot[k]=*a;return 1;
}
int ms_catalog_play_frozen(ms_catalog *c,ms_pool *p,ms_stream *s,unsigned t)
{
    if(!c||!p||!s||s->busy||t>=MS_TRACKS||p->bank!=&c->bank) return 0;
    unsigned k=MS_PCM_SLOTS+t;
    if(!ms_pcm_valid(&c->bank.slot[k])) return 0;
    for(unsigned i=0;i<MS_TRACKS;++i) if(i!=t&&p->part[i].cache==&s->cache[t]) return 0;
    ms_recipe r={0};r.osc[0]=(ms_osc_recipe){1,(uint8_t)k,32768,65536};
    ms_plan plan;if(!ms_plan_compile(&plan,&c->bank,&r)) return 0;
    ms_cache cache={0};cache.bank=&c->bank;cache.generation=c->bank.generation;
    cache.recipe=r;cache.sample=c->bank.slot[k];cache.valid=1;
    ms_pool_stop_track(p,t);s->cache[t]=cache;
    return ms_pool_patch(p,t,&r,&s->cache[t]);
}
int ms_catalog_import(ms_catalog *c,ms_pool *p,ms_stream *s,unsigned k,const ms_pcm_sample *a,const ms_catalog_io *io,unsigned confirmed)
{
    if(!confirmed||!ms_pcm_valid(a)||!io||!io->invalidate||!io->erase||!io->write||!io->read||!io->map||!io->commit) return 0;
    ms_space_info info;
    if(ms_catalog_preflight(c,p,s,k,a->frames,&info)!=MS_SPACE_OK) return 0;
    for(unsigned i=0;i<MS_SAMPLE_SLOTS;++i) {
        const ms_pcm_sample *b=&c->bank.slot[i];
        if(catalog_overlap(a->data,(size_t)a->frames*2u,b->data,(size_t)b->frames*2u)) return 0;
    }
    /* Durable invalidation first. No changes on a failed preflight. */
    if(!io->invalidate(io->ctx,k)) return 0;
    if(!ms_catalog_invalidate(c,p,s,k)) return 0;
    if(k>=MS_PCM_SLOTS) s->cache[k-MS_PCM_SLOTS].valid=0;
    ms_extent e;
    if(!ms_space_reserve(&c->space,k,a->frames*2u,&e)) return 0;
    if(!io->erase(io->ctx,k,e)) goto fail;
    int16_t chunk[MS_STREAM_FRAMES];
    uint32_t crc=ms_bank_crc32(a->data,(size_t)a->frames*2u);
    for(uint32_t pos=0;pos<a->frames;) {
        unsigned n=a->frames-pos;if(n>MS_STREAM_FRAMES)n=MS_STREAM_FRAMES;
        for(unsigned j=0;j<n;++j)chunk[j]=(int16_t)ms_pcm_at(a,pos+j);
        if(!io->write(io->ctx,k,e,pos,chunk,n)) goto fail;
        pos+=n;
    }
    for(uint32_t pos=0;pos<a->frames;) {
        unsigned n=a->frames-pos;if(n>MS_STREAM_FRAMES)n=MS_STREAM_FRAMES;
        if(!io->read(io->ctx,k,e,pos,chunk,n)) goto fail;
        for(unsigned j=0;j<n;++j)if(chunk[j]!=ms_pcm_at(a,pos+j)) goto fail;
        pos+=n;
    }
    const void *data=io->map(io->ctx,k,e);
    if(!data||ms_bank_crc32(data,(size_t)a->frames*2u)!=crc) goto fail;
    ms_render_record rec={a->frames,a->loop_start,a->loop_end,crc};
    ms_pcm_sample mapped={data,a->frames,a->loop_start,a->loop_end};
    if(!io->commit(io->ctx,k,e,&rec)||!ms_catalog_publish(c,k,e,&mapped)) goto fail;
    return 1;
fail:
    /* Uncommitted/failed record must remain invisible. If durable cleanup
     * fails, quarantine its allocation until a reboot/recovery scan. */
    if(io->invalidate(io->ctx,k)) ms_space_release(&c->space,k);
    return 0;
}
