/* SPDX-License-Identifier: GPL-3.0-only */
#include "nor_store.h"
/* Opt-in host probe only. Device builds keep MSD4 until all HAL, UI,
 * installer and native budget checks have passed. */
#ifdef MS_ENABLE_COMPACT_POOL_PROBE
#include "compact_recovery.h"
#define NS_UNITS MS_COMPACT_UNITS
#define NS_UNIT_BYTES MS_COMPACT_UNIT
#define ns_directory_load ms_directory_load_compact
#define ns_directory_commit ms_directory_commit_compact
#else
#define NS_UNITS MS_WAVE_SECTORS
#define NS_UNIT_BYTES MS_FLASH_SECTOR
#define ns_directory_load ms_directory_load
#define ns_directory_commit ms_directory_commit
#endif
static int ns_dir_read(void *x,uint32_t off,void *p,unsigned n)
{ms_nor_store *s=x;return ms_flash_dir_range(off,n)&&s->hal.read(s->hal.ctx,off,p,n);}
static int ns_dir_erase(void *x,uint32_t off)
{ms_nor_store *s=x;return (off==MS_DIR_A||off==MS_DIR_B)&&s->hal.erase(s->hal.ctx,off);}
static int ns_dir_prog(void *x,uint32_t off,const void *p,unsigned n)
{ms_nor_store *s=x;return ms_flash_dir_range(off,n)&&s->hal.program(s->hal.ctx,off,p,n);}
static ms_dir_io ns_dir_io(ms_nor_store *s)
{return (ms_dir_io){s,ns_dir_read,ns_dir_erase,ns_dir_prog};}
int ms_nor_init(ms_nor_store *s,const ms_nor_io *io)
{
    if(!s||!io||!io->read||!io->erase||!io->program||!io->map)return 0;
    *s=(ms_nor_store){0};s->hal=*io;s->slot=MS_NONE;return 1;
}
static int ns_extent(ms_extent e,uint32_t *base,uint32_t *bytes)
{
#ifdef MS_ENABLE_COMPACT_POOL_PROBE
    return ms_compact_extent(e,base,bytes);
#else
    if(!e.count||e.first>=MS_WAVE_SECTORS||e.count>MS_WAVE_SECTORS-e.first)return 0;
    *base=ms_flash_wave_address(e.first);*bytes=e.count*MS_FLASH_SECTOR;
    return ms_flash_wave_range(*base,*bytes);
#endif
}
#ifdef MS_ENABLE_COMPACT_POOL_PROBE
static int ns_cr_read(void *x,uint32_t off,void *p,unsigned n)
{ms_nor_store *s=x;return s->hal.read(s->hal.ctx,off,p,n);}
static int ns_cr_erase(void *x,uint32_t off)
{ms_nor_store *s=x;return s->hal.erase(s->hal.ctx,off);}
static int ns_cr_program(void *x,uint32_t off,const void *p,unsigned n)
{ms_nor_store *s=x;return s->hal.program(s->hal.ctx,off,p,n);}
static int ns_cr_allow(void *x,uint32_t seq,unsigned slot,uint32_t off,uint32_t n)
{
    ms_nor_store *s=x;
    if(seq!=s->sequence||slot>=MS_SAMPLE_SLOTS||s->directory.slot[slot].count||
       !ms_compact_range(off,n))return 0;
    for(unsigned i=0;i<MS_SAMPLE_SLOTS;++i){
        const ms_dir_entry *a=&s->directory.slot[i];uint32_t base,bytes;
        if(!a->count)continue;
        if(!ns_extent((ms_extent){a->first,a->count},&base,&bytes)||
           (off<base+bytes&&base<off+n))return 0;
    }
    return 1;
}
static ms_compact_io ns_cr_io(ms_nor_store *s)
{return (ms_compact_io){s,ns_cr_read,ns_cr_erase,ns_cr_program,ns_cr_allow};}
#endif
static int ns_ready(const ms_nor_store *s)
{return s&&s->mounted&&s->writable&&!s->fault;}
static int ns_fail(ms_nor_store *s)
{s->fault=1;s->writable=0;return 0;}
int ms_nor_mount(ms_nor_store *s,ms_catalog *c,uint64_t gen,unsigned auth)
{
    if(!s||!c||!s->hal.map||!gen)return 0;
    s->mounted=s->writable=0;s->slot=MS_NONE;s->catalog=c;
    if(!ms_catalog_init(c,NS_UNITS,NS_UNIT_BYTES,gen))return 0;
    ms_dir_io io=ns_dir_io(s);
    if(ns_directory_load(&io,&s->directory,&s->sequence)!=1)return ns_fail(s);
#ifdef MS_ENABLE_COMPACT_POOL_PROBE
    ms_compact_io cr=ns_cr_io(s);
    int recovery=ms_compact_recover(&cr,auth);
    if(recovery!=MS_COMPACT_READY&&recovery!=MS_COMPACT_AMBIGUOUS)return ns_fail(s);
    if(recovery==MS_COMPACT_AMBIGUOUS&&!auth)return ns_fail(s);
#endif
    for(unsigned k=0;k<MS_SAMPLE_SLOTS;++k) {
        const ms_dir_entry *a=&s->directory.slot[k];if(!a->count)continue;
        ms_extent e={a->first,a->count};uint32_t off,n;
        if(!ns_extent(e,&off,&n))goto fail;
        const void *data=s->hal.map(s->hal.ctx,off,a->frames*(a->pcm8?1u:2u));
        ms_pcm_sample pcm={data,a->frames,a->loop_start,a->loop_end,a->pcm8};
        ms_name_copy(c->name[k],s->directory.name[k]);
        if(!ms_pcm_valid(&pcm)||ms_bank_crc32(data,ms_pcm_bytes(&pcm))!=a->crc||
           !ms_catalog_publish(c,k,e,&pcm,a->rate))goto fail;
    }
#ifdef MS_ENABLE_COMPACT_POOL_PROBE
    /* Only a successful CRC audit of every committed waveform makes
     * clearing an ambiguous journal safe. No audio sees partial mappings. */
    if(recovery==MS_COMPACT_AMBIGUOUS&&!ms_compact_clear_verified(&cr,auth))goto fail;
#endif
    s->fault=0;s->mounted=1;s->writable=(uint8_t)!!auth;return 1;
fail:
    /* No partial mapping survives a damaged payload. */
    ms_catalog_init(c,NS_UNITS,NS_UNIT_BYTES,gen);return ns_fail(s);
}
int ms_nor_clean_install(ms_nor_store *s,unsigned confirmed)
{
    if(!s||!confirmed||!s->hal.erase||!s->hal.read||!s->hal.program)return 0;
    s->mounted=s->writable=0;s->fault=1;s->slot=MS_NONE;
    /* Caller must hold an external installation lock across resets.
     * No auto-format on bad directory; never erase unrelated hardware data. */
    for(uint32_t off=MS_DIR_A;off<MS_WAVE_LO;off+=MS_FLASH_SECTOR) {
        if(!s->hal.erase(s->hal.ctx,off))return 0;
        uint8_t page[32];
        for(unsigned i=0;i<MS_FLASH_SECTOR;i+=sizeof page) {
            if(!s->hal.read(s->hal.ctx,off+i,page,sizeof page))return 0;
            for(unsigned j=0;j<sizeof page;++j)if(page[j]!=255)return 0;
        }
    }
#ifdef MS_ENABLE_COMPACT_POOL_PROBE
    ms_compact_io cr=ns_cr_io(s);
    if(!ms_compact_clear_verified(&cr,1))return 0;
#endif
    s->directory=(ms_directory){0};s->sequence=0;
    ms_dir_io io=ns_dir_io(s);
    if(!ns_directory_commit(&io,&s->directory,1,&s->sequence))return 0;
    s->fault=0;return 1; /* explicit mount required */
}
static int ns_invalidate(void *x,unsigned k)
{
    ms_nor_store *s=x;if(!ns_ready(s)||k>=MS_SAMPLE_SLOTS)return 0;
    /* Empty is already durable; skip flash wear. */
    if(s->directory.slot[k].count) {
        s->directory.slot[k]=(ms_dir_entry){0};ms_name_copy(s->directory.name[k],0);
        ms_dir_io io=ns_dir_io(s);
        if(!ns_directory_commit(&io,&s->directory,0,&s->sequence))return ns_fail(s);
    }
    s->slot=(uint8_t)k;s->pending=(ms_extent){0};s->written=0;return 1;
}
static int ns_erase(void *x,unsigned k,ms_extent e)
{
    ms_nor_store *s=x;uint32_t off,n;
    if(!ns_ready(s)||k>=MS_SAMPLE_SLOTS||s->slot!=k||s->pending.count||
       s->directory.slot[k].count||!ns_extent(e,&off,&n))return 0;
    for(unsigned i=0;i<MS_SAMPLE_SLOTS;++i) {
        const ms_dir_entry *a=&s->directory.slot[i];
        if(a->count&&e.first<a->first+a->count&&a->first<e.first+e.count)return 0;
    }
#ifdef MS_ENABLE_COMPACT_POOL_PROBE
    ms_compact_io cr=ns_cr_io(s);
    if(!ms_compact_prepare(&cr,e,k,s->sequence))return ns_fail(s);
#else
    for(uint32_t i=0;i<n;i+=MS_FLASH_SECTOR)if(!s->hal.erase(s->hal.ctx,off+i))return ns_fail(s);
#endif
    s->pending=e;s->written=0;s->pcm8=s->catalog?s->catalog->next_pcm8:0;return 1;
}
static int ns_pending(ms_nor_store *s,unsigned k,ms_extent e,uint32_t *base,uint32_t *bytes)
{
    return ns_ready(s)&&k<MS_SAMPLE_SLOTS&&s->slot==k&&e.first==s->pending.first&&
        e.count==s->pending.count&&ns_extent(e,base,bytes);
}
static int ns_write(void *x,unsigned k,ms_extent e,uint32_t pos,const int16_t *data,unsigned n)
{
    ms_nor_store *s=x;uint32_t off,bytes;
    unsigned stride=s->pcm8?1u:2u;
    if(!data||!n||n>MS_STREAM_FRAMES||!ns_pending(s,k,e,&off,&bytes)||
       pos!=s->written||pos>bytes/stride||n>bytes/stride-pos)return 0;
    uint8_t buf[MS_STREAM_FRAMES*2];
    for(unsigned i=0;i<n;++i){uint16_t v=(uint16_t)data[i];if(s->pcm8)buf[i]=(uint8_t)(v>>8);else {buf[2*i]=(uint8_t)v;buf[2*i+1]=(uint8_t)(v>>8);}}
    if(!s->hal.program(s->hal.ctx,off+pos*stride,buf,n*stride))return ns_fail(s);
    s->written+=n;return 1;
}
static int ns_read(void *x,unsigned k,ms_extent e,uint32_t pos,int16_t *data,unsigned n)
{
    ms_nor_store *s=x;uint32_t off,bytes;
    if(!data||!n||n>MS_STREAM_FRAMES||!ns_pending(s,k,e,&off,&bytes)||
       pos>s->written||n>s->written-pos)return 0;
    uint8_t buf[MS_STREAM_FRAMES*2];
    unsigned stride=s->pcm8?1u:2u;
    if(!s->hal.read(s->hal.ctx,off+pos*stride,buf,n*stride))return ns_fail(s);
    ms_pcm_sample a={buf,n,0,0,s->pcm8};for(unsigned i=0;i<n;++i)data[i]=(int16_t)ms_pcm_at(&a,i);
    return 1;
}
static const void *ns_map(void *x,unsigned k,ms_extent e)
{
    ms_nor_store *s=x;uint32_t off,bytes;
    if(!ns_pending(s,k,e,&off,&bytes)||!s->written)return 0;
    return s->hal.map(s->hal.ctx,off,s->written*(s->pcm8?1u:2u));
}
static int ns_commit(void *x,unsigned k,ms_extent e,const ms_render_record *r)
{
    ms_nor_store *s=x;uint32_t off,bytes;
    if(!r||!ns_pending(s,k,e,&off,&bytes)||!r->frames||r->frames!=s->written||r->pcm8!=s->pcm8||
       r->frames>bytes/(s->pcm8?1u:2u)||!ms_rate_valid(r->sample_rate))return 0;
    const void *p=s->hal.map(s->hal.ctx,off,r->frames*(s->pcm8?1u:2u));
    ms_pcm_sample a={p,r->frames,r->loop_start,r->loop_end,s->pcm8};
    if(!ms_pcm_valid(&a)||ms_bank_crc32(p,ms_pcm_bytes(&a))!=r->crc)return 0;
    s->directory.slot[k]=(ms_dir_entry){(uint16_t)e.first,(uint16_t)e.count,(uint16_t)ms_rate_hz(r->sample_rate),
        r->frames,r->loop_start,r->loop_end,r->crc,s->pcm8};
    if(s->catalog&&s->catalog->next_name[0])ms_name_copy(s->directory.name[k],s->catalog->next_name);
    else ms_name_default(s->directory.name[k],k);
    ms_dir_io io=ns_dir_io(s);
    if(!ns_directory_commit(&io,&s->directory,0,&s->sequence))return ns_fail(s);
    if(s->catalog)ms_name_copy(s->catalog->name[k],s->directory.name[k]);
    s->slot=MS_NONE;s->pending=(ms_extent){0};s->written=0;return 1;
}
ms_catalog_io ms_nor_catalog_io(ms_nor_store *s)
{return (ms_catalog_io){s,ns_invalidate,ns_erase,ns_write,ns_read,ns_map,ns_commit};}
