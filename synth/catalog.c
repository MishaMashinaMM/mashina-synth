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
    if(c->replacing)return 0; /* exclusively inside globally silenced mutation */
    const ms_pcm_sample *a=&c->bank.slot[k];
    for(unsigned t=0;t<MS_TRACKS;++t) {
        const ms_part *part=&p->part[t];
        if(part->direct_slot==k||(part->configured&&ms_recipe_uses_slot(&part->recipe,k))) return 1;
        const ms_cache *cache=part->cache;
        if(cache&&cache->valid&&catalog_overlap(a->data,ms_pcm_bytes(a),
            cache->sample.data,ms_pcm_bytes(&cache->sample))) return 1;
    }
    return 0;
}
unsigned ms_catalog_preflight_format(const ms_catalog *c,const ms_pool *p,const ms_stream *s,unsigned k,uint32_t frames,unsigned pcm8,ms_space_info *info)
{
    if(!c||k>=MS_SAMPLE_SLOTS||!frames||frames>UINT32_MAX/2u||pcm8>1||!info) return MS_SPACE_BAD;
    unsigned rc=ms_space_plan(&c->space,k,frames*(pcm8?1u:2u),info);
    if(rc==MS_SPACE_OK&&catalog_locked(c,p,s,k)) {info->status=MS_CATALOG_IN_USE;return MS_CATALOG_IN_USE;}
    return rc;
}
unsigned ms_catalog_preflight(const ms_catalog *c,const ms_pool *p,const ms_stream *s,unsigned k,uint32_t frames,ms_space_info *info)
{return ms_catalog_preflight_format(c,p,s,k,frames,0,info);}
int ms_catalog_invalidate(ms_catalog *c,const ms_pool *p,const ms_stream *s,unsigned k)
{
    if(!c||k>=MS_SAMPLE_SLOTS||catalog_locked(c,p,s,k)) return 0;
    if(!ms_space_release(&c->space,k)) return 0;
    c->bank.slot[k]=(ms_pcm_sample){0};c->bank.sample_rate[k]=0;ms_name_copy(c->name[k],0);
    return 1;
}
int ms_catalog_publish(ms_catalog *c,unsigned k,ms_extent e,const ms_pcm_sample *a,unsigned hz)
{
    if(!c||k>=MS_SAMPLE_SLOTS||!ms_rate_valid(hz)||c->bank.slot[k].data||!ms_pcm_valid(a)||
       !e.count||!c->space.sector_bytes||e.count>UINT32_MAX/c->space.sector_bytes||
       (uint64_t)a->frames*ms_pcm_stride(a)>(uint64_t)e.count*c->space.sector_bytes) return 0;
    /* No alternate alias is stored in a second slot. */
    for(unsigned i=0;i<MS_SAMPLE_SLOTS;++i) if(i!=k) {
        const ms_pcm_sample *b=&c->bank.slot[i];
        if(catalog_overlap(a->data,ms_pcm_bytes(a),b->data,ms_pcm_bytes(b))) return 0;
    }
    if(c->space.track[k].count&&(c->space.track[k].first!=e.first||c->space.track[k].count!=e.count)) return 0;
    if(!ms_space_restore(&c->space,k,e)) return 0;
    c->bank.slot[k]=*a;c->bank.sample_rate[k]=(uint16_t)ms_rate_hz(hz);
    if(!c->name[k][0]){if(c->next_name[0])ms_name_copy(c->name[k],c->next_name);else ms_name_default(c->name[k],k);}
    return 1;
}
int ms_catalog_play_direct(ms_catalog *c,ms_pool *p,ms_stream *s,unsigned t,unsigned k)
{
    if(!c||!p||!s||s->busy||t>=MS_TRACKS||k>=MS_SAMPLE_SLOTS||p->bank!=&c->bank) return 0;
    if(!ms_pcm_valid(&c->bank.slot[k])) return 0;
    return ms_pool_select_direct(p,t,k);
}
int ms_catalog_import(ms_catalog *c,ms_pool *p,ms_stream *s,unsigned k,const ms_pcm_sample *a,unsigned hz,const ms_catalog_io *io,unsigned confirmed)
{
    if(!confirmed||!ms_rate_valid(hz)||!ms_pcm_valid(a)||!io||!io->invalidate||!io->erase||!io->write||!io->read||!io->map||!io->commit) return 0;
    ms_space_info info;
    if(!c||k>=MS_SAMPLE_SLOTS||catalog_locked(c,p,s,k)||ms_space_plan(&c->space,k,(uint32_t)ms_pcm_bytes(a),&info)!=MS_SPACE_OK)return 0;
    for(unsigned i=0;i<MS_SAMPLE_SLOTS;++i) {
        const ms_pcm_sample *b=&c->bank.slot[i];
        if(catalog_overlap(a->data,ms_pcm_bytes(a),b->data,ms_pcm_bytes(b))) return 0;
    }
    /* Durable invalidation first. No changes on a failed preflight. */
    if(!io->invalidate(io->ctx,k)) return 0;
    const ms_pcm_sample *old=&c->bank.slot[k];
    for(unsigned t=0;t<MS_TRACKS;++t) if(s->cache[t].valid&&catalog_overlap(old->data,ms_pcm_bytes(old),
        s->cache[t].sample.data,ms_pcm_bytes(&s->cache[t].sample))) s->cache[t].valid=0;
    if(!ms_catalog_invalidate(c,p,s,k)) return 0;
    ms_extent e;
    if(!ms_space_reserve(&c->space,k,(uint32_t)ms_pcm_bytes(a),&e))return 0;
    c->next_pcm8=a->pcm8;int erased=io->erase(io->ctx,k,e);c->next_pcm8=0;if(!erased)goto fail;
    int16_t chunk[MS_STREAM_FRAMES];
    uint32_t crc=ms_bank_crc32(a->data,ms_pcm_bytes(a));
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
    if(!data||ms_bank_crc32(data,ms_pcm_bytes(a))!=crc) goto fail;
    ms_render_record rec={a->frames,a->loop_start,a->loop_end,crc,(uint16_t)ms_rate_hz(hz),a->pcm8};
    ms_pcm_sample mapped={data,a->frames,a->loop_start,a->loop_end,a->pcm8};
    if(!io->commit(io->ctx,k,e,&rec)||!ms_catalog_publish(c,k,e,&mapped,hz)) goto fail;
    return 1;
fail:
    /* Uncommitted/failed record must remain invisible. If durable cleanup
     * fails, quarantine its allocation until a reboot/recovery scan. */
    if(io->invalidate(io->ctx,k)) ms_space_release(&c->space,k);
    return 0;
}

static int catalog_freeze_fits(void *x,unsigned t,uint32_t frames)
{
    ms_catalog_freezer *f=x;ms_catalog *c=f->catalog;ms_pool *p=f->pool;
    if(t>=MS_TRACKS||!frames||frames>UINT32_MAX/2u||p->bank!=&c->bank) return 0;
    unsigned k=f->destination;
    if(k>=MS_SAMPLE_SLOTS) return 0;
    const ms_pcm_sample *a=&c->bank.slot[k];
    for(unsigned i=0;i<MS_TRACKS;++i) {
        const ms_part *part=&p->part[i];
        if(part->direct_slot==k||(part->configured&&ms_recipe_uses_slot(&part->recipe,k))) return 0;
        const ms_cache *cache=part->cache;
        if(i!=t&&cache&&cache->valid&&catalog_overlap(a->data,ms_pcm_bytes(a),
            cache->sample.data,ms_pcm_bytes(&cache->sample))) return 0;
    }
    ms_space_info info;return ms_space_plan(&c->space,k,frames*(f->pcm8?1u:2u),&info)==MS_SPACE_OK;
}
static int catalog_freeze_save(void *x,unsigned t,const ms_recipe *r,const ms_live *l,const ms_render_spec *spec)
{
    ms_catalog_freezer *f=x;return f->save_recipe(f->io.ctx,t,r,l,spec);
}
static int catalog_freeze_invalidate(void *x,unsigned t)
{
    (void)t;
    ms_catalog_freezer *f=x;unsigned k=f->destination;
    /* A failed durable invalidation leaves allocation quarantined. Do not
     * expose a descriptor again until recovery has verified the record. */
    const ms_pcm_sample *old=&f->catalog->bank.slot[k];
    for(unsigned i=0;i<MS_TRACKS;++i) if(f->stream->cache[i].valid&&catalog_overlap(old->data,ms_pcm_bytes(old),
        f->stream->cache[i].sample.data,ms_pcm_bytes(&f->stream->cache[i].sample))) f->stream->cache[i].valid=0;
    f->catalog->bank.slot[k]=(ms_pcm_sample){0};f->catalog->bank.sample_rate[k]=0;ms_name_copy(f->catalog->name[k],0);
    if(!f->io.invalidate(f->io.ctx,k)) return 0;
    return ms_space_release(&f->catalog->space,k);
}
static int catalog_freeze_reserve(void *x,unsigned t,uint32_t frames)
{
    (void)t;
    ms_catalog_freezer *f=x;
    return frames<=UINT32_MAX/2u&&ms_space_reserve(&f->catalog->space,f->destination,frames*(f->pcm8?1u:2u),0);
}
static int catalog_freeze_erase(void *x,unsigned t)
{
    (void)t;
    ms_catalog_freezer *f=x;unsigned k=f->destination;
    f->catalog->next_pcm8=f->pcm8;int ok=f->io.erase(f->io.ctx,k,f->catalog->space.track[k]);f->catalog->next_pcm8=0;return ok;
}
static int catalog_freeze_write(void *x,unsigned t,uint32_t pos,const int16_t *data,unsigned n)
{
    (void)t;
    ms_catalog_freezer *f=x;unsigned k=f->destination;
    return f->io.write(f->io.ctx,k,f->catalog->space.track[k],pos,data,n);
}
static int catalog_freeze_read(void *x,unsigned t,uint32_t pos,int16_t *data,unsigned n)
{
    (void)t;
    ms_catalog_freezer *f=x;unsigned k=f->destination;
    return f->io.read(f->io.ctx,k,f->catalog->space.track[k],pos,data,n);
}
static const void *catalog_freeze_map(void *x,unsigned t)
{
    (void)t;
    ms_catalog_freezer *f=x;unsigned k=f->destination;
    return f->io.map(f->io.ctx,k,f->catalog->space.track[k]);
}
static int catalog_freeze_commit(void *x,unsigned t,const ms_recipe *r,uint64_t gen,const ms_render_record *record)
{
    (void)t;
    ms_catalog_freezer *f=x;unsigned k=f->destination;ms_extent e=f->catalog->space.track[k];
    (void)r;
    if(gen!=f->catalog->bank.generation) return 0;
    const void *data=f->io.map(f->io.ctx,k,e);
    ms_pcm_sample a={data,record->frames,record->loop_start,record->loop_end,record->pcm8};
    if(record->pcm8!=f->pcm8||!ms_pcm_valid(&a)||ms_bank_crc32(data,ms_pcm_bytes(&a))!=record->crc) return 0;
    return f->io.commit(f->io.ctx,k,e,record)&&ms_catalog_publish(f->catalog,k,e,&a,record->sample_rate);
}
int ms_catalog_connect_freezer(ms_catalog_freezer *f,ms_catalog *c,ms_pool *p,ms_stream *s,const ms_catalog_io *io,
    int (*save)(void *,unsigned,const ms_recipe *,const ms_live *,const ms_render_spec *))
{
    if(!f||!c||!p||!s||!io||!save||!io->invalidate||!io->erase||!io->write||!io->read||!io->map||!io->commit||
       !ms_space_valid(&c->space)||!c->bank.generation) return 0;
    *f=(ms_catalog_freezer){c,p,s,*io,MS_SAMPLE_SLOTS,save};
    const ms_stream_io bridge={f,catalog_freeze_save,catalog_freeze_invalidate,catalog_freeze_erase,
       catalog_freeze_write,catalog_freeze_read,catalog_freeze_map,catalog_freeze_commit,catalog_freeze_fits,catalog_freeze_reserve};
    ms_stream_init(s,&bridge);
    ms_stream_bank(s,p,&c->bank);
    return 1;
}

int ms_catalog_freeze_begin(ms_catalog_freezer *f,unsigned t,unsigned k,const ms_render_spec *spec,unsigned confirmed)
{
    if(!f||!confirmed||f->stream->busy||t>=MS_TRACKS||k>=MS_SAMPLE_SLOTS||f->pool->part[t].direct_slot<MS_SAMPLE_SLOTS) return 0;
    if(!ms_render_spec_valid(spec))return 0;
    f->destination=k;f->pcm8=spec->pcm8;
    return ms_stream_begin(f->stream,f->pool,t,spec,confirmed);
}
int ms_catalog_render_begin(ms_catalog_freezer *f,unsigned t,unsigned k,const ms_render_spec *spec,unsigned confirmed)
{
    ms_space_info info;
    if(!f||!confirmed||!ms_render_spec_valid(spec)||t>=MS_TRACKS||
       ms_catalog_preflight_format(f->catalog,f->pool,f->stream,k,spec->frames,spec->pcm8,&info)!=MS_SPACE_OK)return 0;
    f->destination=k;f->pcm8=spec->pcm8;
    return ms_stream_begin_export(f->stream,f->pool,t,spec,confirmed);
}
int ms_catalog_import_bank(ms_catalog *c,ms_pool *p,ms_stream *s,const uint8_t *data,size_t len,
    const ms_catalog_io *io,unsigned confirmed,uint64_t *completed)
{
    if(completed)*completed=0;
    unsigned count;
    if(!c||!confirmed||!io||!ms_universal_inspect(data,len,&count)) return 0;
    for(unsigned k=0;k<MS_SAMPLE_SLOTS;++k) {
        const ms_pcm_sample *a=&c->bank.slot[k];
        if(catalog_overlap(data,len,a->data,ms_pcm_bytes(a)))return 0;
    }
    ms_space simulated=c->space;
    uint32_t pos=16u+ms_universal_stride(data)*count;
    for(unsigned i=0;i<count;++i) {
        ms_pcm_sample a;unsigned k,hz;
        if(!ms_universal_entry(data,len,i,&pos,&k,&hz,&a)||
           catalog_locked(c,p,s,k)||!ms_space_release(&simulated,k)||
           !ms_space_reserve(&simulated,k,(uint32_t)ms_pcm_bytes(&a),0)) return 0;
    }
    pos=16u+ms_universal_stride(data)*count;
    for(unsigned i=0;i<count;++i) {
        ms_pcm_sample a;unsigned k,hz;
        if(!ms_universal_entry(data,len,i,&pos,&k,&hz,&a))return 0;
        ms_name_copy(c->next_name,ms_universal_stride(data)==32?(const char *)(data+16u+32u*i+16u):0);
        int ok=ms_catalog_import(c,p,s,k,&a,hz,io,1);ms_name_copy(c->next_name,0);if(!ok)return 0;
        if(completed)*completed|=UINT64_C(1)<<k;
    }
    return 1;
}
static void catalog_put32(uint8_t *p,uint32_t x)
{
    for(unsigned i=0;i<4;++i)p[i]=(uint8_t)(x>>(8u*i));
}
static uint32_t catalog_crc_update(uint32_t crc,const uint8_t *p,size_t n)
{
    for(size_t i=0;i<n;++i) {
        crc^=p[i];
        for(unsigned j=0;j<8;++j)crc=(crc>>1)^(0xEDB88320u&(0u-(crc&1u)));
    }
    return crc;
}
static void catalog_entry_bytes(uint8_t *e,unsigned k,unsigned hz,const ms_pcm_sample *a)
{
    catalog_put32(e,k|(hz<<8)|((uint32_t)a->pcm8<<24));catalog_put32(e+4,a->frames);
    catalog_put32(e+8,a->loop_start);catalog_put32(e+12,a->loop_end);
}
int ms_catalog_export(const ms_catalog *c,uint64_t mask,ms_catalog_sink sink,void *ctx)
{
    if(!c||!sink||!ms_space_valid(&c->space))return 0;
    if(!mask)mask=UINT64_MAX;
    uint64_t present=0;unsigned count=0;uint32_t total=16;
    uint8_t entry[32],header[16]={0};
    uint32_t crc=UINT32_MAX;
    for(unsigned k=0;k<MS_SAMPLE_SLOTS;++k) {
        const ms_pcm_sample *a=&c->bank.slot[k];
        if(!(mask&(UINT64_C(1)<<k))||!a->data)continue;
        if(!ms_pcm_valid(a)||!ms_rate_valid(c->bank.sample_rate[k])||total>UINT32_MAX-32||
           ms_pcm_bytes(a)>UINT32_MAX-total-32)return 0;
        total+=32+(uint32_t)ms_pcm_bytes(a);present|=UINT64_C(1)<<k;++count;
        catalog_entry_bytes(entry,k,ms_rate_hz(c->bank.sample_rate[k]),a);
        ms_name_copy((char *)(entry+16),c->name[k]);crc=catalog_crc_update(crc,entry,32);
    }
    if(!count)return 0;
    for(unsigned k=0;k<MS_SAMPLE_SLOTS;++k)if(present&(UINT64_C(1)<<k)) {
        const ms_pcm_sample *a=&c->bank.slot[k];
        crc=catalog_crc_update(crc,a->data,ms_pcm_bytes(a));
    }
    header[0]='M';header[1]='S';header[2]='U';header[3]='4';
    catalog_put32(header+4,total);catalog_put32(header+8,~crc);catalog_put32(header+12,count);
    if(!sink(ctx,header,16))return 0;
    for(unsigned k=0;k<MS_SAMPLE_SLOTS;++k)if(present&(UINT64_C(1)<<k)) {
        catalog_entry_bytes(entry,k,ms_rate_hz(c->bank.sample_rate[k]),&c->bank.slot[k]);
        ms_name_copy((char *)(entry+16),c->name[k]);if(!sink(ctx,entry,32))return 0;
    }
    for(unsigned k=0;k<MS_SAMPLE_SLOTS;++k)if(present&(UINT64_C(1)<<k)) {
        const ms_pcm_sample *a=&c->bank.slot[k];const uint8_t *data=a->data;
        size_t left=ms_pcm_bytes(a);
        while(left) {
            size_t n=left>MS_STREAM_FRAMES*2u?MS_STREAM_FRAMES*2u:left;
            if(!sink(ctx,data,n))return 0;
            data+=n;left-=n;
        }
    }
    return 1;
}
