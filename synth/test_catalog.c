/* SPDX-License-Identifier: GPL-3.0-only */
#include "catalog.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
enum { SECTORS=24, FRAMES=16 };
typedef struct { int16_t pcm[SECTORS*FRAMES]; unsigned valid[MS_SAMPLE_SLOTS],calls,fail; } mock_catalog;
static int invalid(void *x,unsigned k){mock_catalog *m=x;++m->calls;m->valid[k]=0;return 1;}
static int erase(void *x,unsigned k,ms_extent e){mock_catalog *m=x;assert(!m->valid[k]);memset(m->pcm+e.first*FRAMES,255,e.count*FRAMES*2u);return 1;}
static int write_chunk(void *x,unsigned k,ms_extent e,uint32_t pos,const int16_t *v,unsigned n){mock_catalog *m=x;assert(!m->valid[k]&&pos+n<=e.count*FRAMES);memcpy(m->pcm+e.first*FRAMES+pos,v,n*2u);return 1;}
static int read_chunk(void *x,unsigned k,ms_extent e,uint32_t pos,int16_t *v,unsigned n){mock_catalog *m=x;(void)k;assert(pos+n<=e.count*FRAMES);memcpy(v,m->pcm+e.first*FRAMES+pos,n*2u);if(m->fail)v[0]^=1;return 1;}
static const void *map_chunk(void *x,unsigned k,ms_extent e){mock_catalog *m=x;(void)k;return m->pcm+e.first*FRAMES;}
static int commit(void *x,unsigned k,ms_extent e,const ms_render_record *r){mock_catalog *m=x;assert(!m->valid[k]&&r->frames<=e.count*FRAMES);m->valid[k]=1;return 1;}
static int save(void *x,unsigned t,const ms_recipe *r,const ms_live *l,const ms_render_spec *spec)
{ (void)x;(void)t;(void)r;(void)l;(void)spec;return 1; }
static int finish(ms_stream *s,ms_pool *p){int rc;do{rc=ms_stream_step(s,p);}while(!rc);return rc;}
typedef struct {uint8_t data[2048];size_t len;} blob_sink;
static int collect(void *x,const uint8_t *p,size_t n)
{blob_sink *b=x;if(n>sizeof b->data-b->len)return 0;memcpy(b->data+b->len,p,n);b->len+=n;return 1;}
int main(void)
{
    ms_catalog c;ms_pool p;ms_stream s;mock_catalog m={0};
    const ms_catalog_io io={&m,invalid,erase,write_chunk,read_chunk,map_chunk,commit};
    static int16_t src[SECTORS*FRAMES],small[32];
    for(unsigned i=0;i<32;++i)small[i]=(int16_t)(1000+i);
    ms_pcm_sample a={src,SECTORS*FRAMES,0,0},b={small,32,0,32};
    assert(ms_catalog_init(&c,SECTORS,FRAMES*2,1));ms_pool_init(&p,24,48);ms_stream_init(&s,0);ms_stream_bank(&s,&p,&c.bank);
    /* Either type can occupy the entire physical pool. */
    assert(ms_catalog_import(&c,&p,&s,0,&a,0,&io,1));
    assert(c.space.track[0].count==SECTORS);
    assert(!ms_catalog_import(&c,&p,&s,8,&b,0,&io,1));
    assert(ms_catalog_import(&c,&p,&s,0,&b,0,&io,1));
    assert(ms_catalog_import(&c,&p,&s,8,&b,0,&io,1));
    assert(ms_catalog_import(&c,&p,&s,11,&b,0,&io,1));
    assert(ms_catalog_play_direct(&c,&p,&s,0,8));
    p.part[0].live=(ms_live){32768,32768,32768,64};
    assert(ms_pool_note_on(&p,0,60,127,65536));
    int32_t out[32];ms_pool_render_track(&p,0,out,32);
    for(unsigned i=0;i<32;++i)assert(out[i]==small[i]);
    assert(ms_pool_readers(&p)==1&&ms_pool_cost(&p)==MS_FROZEN_COST);
    /* Another recipe uses F1 without duplicating waveform data. */
    ms_recipe r={0};r.osc[0]=(ms_osc_recipe){1,8,32768,65536};
    assert(ms_pool_patch(&p,1,&r,0));ms_plan plan;
    assert(ms_plan_compile(&plan,&c.bank,&r));
    ms_voice v;assert(ms_voice_start(&v,&plan,65536,32768));
    assert(v.osc[0].sample->data==c.bank.slot[8].data);
    unsigned calls=m.calls;ms_space_info inf;
    assert(ms_catalog_preflight(&c,&p,&s,8,32,&inf)==MS_CATALOG_IN_USE);
    assert(!ms_catalog_import(&c,&p,&s,8,&b,0,&io,1)&&m.calls==calls);
    /* Unrelated slot replacement preserves existing active voices. */
    assert(ms_catalog_import(&c,&p,&s,7,&b,0,&io,1)&&ms_pool_notes(&p)==1);
    assert(ms_catalog_import(&c,&p,&s,11,&b,0,&io,1));
    m.fail=1;assert(!ms_catalog_import(&c,&p,&s,11,&b,0,&io,1));
    assert(!c.bank.slot[11].data&&!m.valid[11]&&!c.space.track[11].count);
    m.fail=0;
    assert(ms_space_valid(&c.space));
    ms_pool_bank(&p,0);assert(ms_catalog_init(&c,SECTORS,FRAMES*2,2));ms_stream_bank(&s,&p,&c.bank);
    /* Reset configured recipes explicitly for this all-frozen setup. */
    ms_pool_init(&p,24,48);ms_stream_bank(&s,&p,&c.bank);
    assert(ms_catalog_import(&c,&p,&s,11,&a,0,&io,1)&&c.space.track[11].count==SECTORS);
    ms_pool_bank(&p,0);assert(ms_catalog_init(&c,SECTORS,FRAMES*2,3));ms_pool_init(&p,24,48);
    ms_catalog_freezer freezer;assert(ms_catalog_connect_freezer(&freezer,&c,&p,&s,&io,save));
    assert(ms_catalog_import(&c,&p,&s,0,&b,0,&io,1));
    r.osc[0].slot=0;assert(ms_pool_patch(&p,0,&r,0));
    ms_render_spec spec={64,0,0,1,0};
    assert(ms_catalog_freeze_begin(&freezer,0,8,&spec,1)&&finish(&s,&p)==1);
    assert(c.bank.slot[8].data==s.cache[0].sample.data&&c.space.track[8].count==4);
    r.osc[0].slot=8;r.fold=12000;assert(ms_pool_patch(&p,1,&r,0));
    spec.sample_rate=22050;
    assert(ms_catalog_freeze_begin(&freezer,1,63,&spec,1)&&finish(&s,&p)==1);
    assert(c.bank.sample_rate[63]==22050&&s.cache[1].sample_rate==22050);
    assert(c.bank.slot[63].data==s.cache[1].sample.data&&c.space.track[63].count==4);
    assert(memcmp(c.bank.slot[8].data,c.bank.slot[63].data,128));
    calls=m.calls;assert(!ms_catalog_freeze_begin(&freezer,0,8,&spec,1)&&m.calls==calls);
    assert(ms_pool_patch(&p,2,&(ms_recipe){.osc={{1,10,32768,65536}}},0));
    assert(!ms_catalog_freeze_begin(&freezer,2,10,&spec,1));
    assert(ms_space_valid(&c.space));
    assert(ms_catalog_import(&c,&p,&s,62,&b,11025,&io,1));
    blob_sink blob={0};
    assert(ms_catalog_export(&c,0,collect,&blob));
    unsigned count;assert(ms_universal_inspect(blob.data,blob.len,&count)&&count==4);
    static mock_catalog m2;ms_catalog c2;ms_pool p2;ms_stream s2;
    const ms_catalog_io io2={&m2,invalid,erase,write_chunk,read_chunk,map_chunk,commit};
    assert(ms_catalog_init(&c2,SECTORS,FRAMES*2,4));ms_pool_init(&p2,24,48);ms_stream_init(&s2,0);ms_stream_bank(&s2,&p2,&c2.bank);
    uint64_t completed=0;
    assert(ms_catalog_import_bank(&c2,&p2,&s2,blob.data,blob.len,&io2,1,&completed)&&completed==(UINT64_C(1)|UINT64_C(1)<<8|UINT64_C(1)<<62|UINT64_C(1)<<63));
    assert(!memcmp(c2.bank.slot[63].data,c.bank.slot[63].data,128));
    assert(c2.bank.sample_rate[62]==11025&&c2.bank.sample_rate[63]==22050);
    assert(ms_catalog_play_direct(&c2,&p2,&s2,1,62));
    assert(ms_pool_note_on(&p2,1,60,127,65536));
    assert(p2.reader[p2.note[0].reader[0]].pcm.step_q16==16384);
    calls=m2.calls;assert(!ms_catalog_import_bank(&c2,&p2,&s2,blob.data,blob.len,&io2,1,&completed)&&!completed&&m2.calls==calls);
    blob.data[blob.len-1]^=1;assert(!ms_catalog_import_bank(&c2,&p2,&s2,blob.data,blob.len,&io2,1,&completed)&&m2.calls==calls);
    puts("64 universal slots, arbitrary freeze destination, direct playback, mixed rate bank round trip and dependency locks passed");
    return 0;
}
