/* SPDX-License-Identifier: GPL-3.0-only */
#include "nor_store.h"
#ifdef MS_ENABLE_COMPACT_POOL_PROBE
#include "compact_layout.h"
#define TEST_UNIT MS_COMPACT_UNIT
#define TEST_CUTS 240
#else
#define TEST_UNIT MS_FLASH_SECTOR
#define TEST_CUTS 136
#endif
#define TEST_COUNT(n) (((n)+TEST_UNIT-1)/TEST_UNIT)
#include <assert.h>
#include <stdio.h>
#include <string.h>
typedef struct {uint8_t flash[MS_WAVE_RETIRED_HI-MS_WAVE_TAIL_LO];unsigned writes,fail;} mock;
static int range(uint32_t off,unsigned n)
{return ms_flash_wave_range(off,n)||ms_flash_dir_range(off,n)||ms_flash_project_range(off,n);}
static int read_n(void *x,uint32_t off,void *p,unsigned n)
{mock *m=x;assert(range(off,n));memcpy(p,m->flash+off-MS_WAVE_TAIL_LO,n);return 1;}
static int erase_n(void *x,uint32_t off)
{mock *m=x;assert(range(off,4096)&&!(off&4095));if(++m->writes==m->fail)return 0;memset(m->flash+off-MS_WAVE_TAIL_LO,255,4096);return 1;}
static int prog_n(void *x,uint32_t off,const void *src,unsigned n)
{mock *m=x;assert(range(off,n));const uint8_t *p=src;uint8_t *q=m->flash+off-MS_WAVE_TAIL_LO;
 unsigned limit=++m->writes==m->fail?n/2:n;for(unsigned i=0;i<limit;++i){assert((q[i]&p[i])==p[i]);q[i]&=p[i];}return limit==n;}
static const void *map_n(void *x,uint32_t off,unsigned n)
{mock *m=x;assert(ms_flash_wave_range(off,n));return m->flash+off-MS_WAVE_TAIL_LO;}
static int save_recipe(void *x,unsigned t,const ms_recipe *r,const ms_live *l,const ms_render_spec *spec)
{(void)x;(void)t;(void)r;(void)l;(void)spec;return 1;} /* journal tested separately later */
static int finish(ms_stream *s,ms_pool *p){int rc;do{rc=ms_stream_step(s,p);}while(!rc);return rc;}
int main(void)
{
    static mock m,baseline;
    memset(m.flash,0x55,sizeof m.flash);
    ms_nor_io hal={&m,read_n,erase_n,prog_n,map_n};
    static ms_nor_store store;static ms_catalog c;static ms_pool p;static ms_stream s;static ms_catalog_freezer f;
    assert(ms_nor_init(&store,&hal));
    assert(!ms_nor_mount(&store,&c,1,1)&&!m.writes);
    assert(!ms_nor_clean_install(&store,0)&&!m.writes);
    assert(ms_nor_clean_install(&store,1)&&ms_nor_mount(&store,&c,1,0));
    ms_pool_init(&p,24,48);ms_catalog_io io=ms_nor_catalog_io(&store);
    assert(ms_catalog_connect_freezer(&f,&c,&p,&s,&io,save_recipe));
    static int16_t a[64],b[64];for(unsigned i=0;i<64;++i){a[i]=i*100;b[i]=i*200;}
    ms_pcm_sample aa={a,64,0,64},bb={b,64,0,64};
    unsigned calls=m.writes;
    assert(!ms_catalog_import(&c,&p,&s,0,&aa,8000,&io,1)&&m.writes==calls);
    assert(ms_nor_mount(&store,&c,2,1));ms_stream_bank(&s,&p,&c.bank);
    assert(ms_catalog_import(&c,&p,&s,0,&aa,8000,&io,1));
    assert(ms_catalog_import(&c,&p,&s,63,&bb,16000,&io,1));
#ifdef MS_ENABLE_COMPACT_POOL_PROBE
    uint32_t aoff,abytes,boff,bbytes;
    assert(ms_compact_extent(c.space.track[0],&aoff,&abytes));
    assert(ms_compact_extent(c.space.track[63],&boff,&bbytes));
    assert(aoff/MS_FLASH_SECTOR==boff/MS_FLASH_SECTOR&&aoff!=boff);
    assert(ms_directory_valid_compact(&store.directory));
    assert(!ms_directory_valid(&store.directory));
#endif
    baseline=m;
    static uint8_t raw8[3000];static int16_t raw16[3000];
    for(unsigned i=0;i<3000;++i){raw8[i]=(uint8_t)i;raw16[i]=(int16_t)((i%256<128?(int)(i%256):(int)(i%256)-256)*256);}
    ms_pcm_sample u8={raw8,3000,0,3000,1},u16={raw16,3000,0,3000,0};
    ms_pcm_voice v8,v16;assert(ms_pcm_start(&v8,&u8,23456)&&ms_pcm_start(&v16,&u16,23456));
    for(unsigned i=0;i<10000;++i)assert(ms_pcm_next(&v8)==ms_pcm_next(&v16));
    assert(ms_catalog_import(&c,&p,&s,20,&u8,22050,&io,1));
    assert(ms_catalog_import(&c,&p,&s,21,&u16,22050,&io,1));
    assert(c.space.track[20].count==TEST_COUNT(3000)&&c.space.track[21].count==TEST_COUNT(6000));
    assert(ms_nor_init(&store,&hal)&&ms_nor_mount(&store,&c,8,1));
    assert(c.bank.slot[20].pcm8&&!c.bank.slot[21].pcm8);
    for(unsigned i=0;i<3000;++i)assert(ms_pcm_at(&c.bank.slot[20],i)==ms_pcm_at(&c.bank.slot[21],i));
    /* Cut each erase/program of replace: previous waveform, new waveform,
     * or empty destination, but never partial data nor lost other slot. */
    for(unsigned cut=1;cut<=TEST_CUTS;++cut) {
        m=baseline;m.writes=0;m.fail=cut;
        assert(ms_nor_init(&store,&hal)&&ms_nor_mount(&store,&c,3,1));
        ms_pool_init(&p,24,48);ms_stream_bank(&s,&p,&c.bank);
        (void)ms_catalog_import(&c,&p,&s,0,&bb,12345,&io,1);
        m.fail=0;
        assert(ms_nor_init(&store,&hal)&&ms_nor_mount(&store,&c,4,1));
        assert(c.bank.slot[63].data&&ms_pcm_at(&c.bank.slot[63],63)==12600);
        if(c.bank.slot[0].data) {
            int32_t end=ms_pcm_at(&c.bank.slot[0],63);
            assert((end==6300&&c.bank.sample_rate[0]==8000)||(end==12600&&c.bank.sample_rate[0]==12345));
        }
    }
    m=baseline;assert(ms_nor_init(&store,&hal)&&ms_nor_mount(&store,&c,5,1));
    ms_pool_init(&p,24,48);assert(ms_catalog_connect_freezer(&f,&c,&p,&s,&io,save_recipe));
    ms_recipe r={0};r.osc[0]=(ms_osc_recipe){1,0,32768,65536};
    assert(ms_pool_patch(&p,0,&r,0));
    ms_render_spec spec={128,32,8,1,11025};
    assert(ms_catalog_freeze_begin(&f,0,62,&spec,1)&&finish(&s,&p)==1);
    ms_render_spec spec8={3000,32,8,1,22050,1};
    assert(ms_catalog_render_begin(&f,0,61,&spec8,1)&&finish(&s,&p)==1);
    assert(c.bank.slot[61].pcm8&&c.space.track[61].count==TEST_COUNT(3000)&&c.bank.slot[61].frames==3000);
    assert(ms_nor_init(&store,&hal)&&ms_nor_mount(&store,&c,6,1)&&c.bank.sample_rate[62]==11025&&c.bank.slot[62].loop_start==40);
    assert(c.bank.slot[61].pcm8&&c.bank.slot[61].frames==3000&&c.bank.slot[61].loop_start==40);
    uint32_t off=(uint32_t)((const uint8_t *)c.bank.slot[62].data-m.flash);
    m.flash[off]^=1;
    assert(!ms_nor_mount(&store,&c,7,1)&&!c.bank.slot[0].data&&!store.writable);
    assert(ms_nor_clean_install(&store,1)&&ms_nor_mount(&store,&c,8,1));
    for(unsigned i=0;i<64;++i)assert(!c.bank.slot[i].data);
#ifdef MS_ENABLE_COMPACT_POOL_PROBE
    printf("MSD5 integrated NOR catalog: %u replacement interruptions, shared-sector preservation, PCM8/16, render and reboot passed\n",TEST_CUTS);
#endif
    puts("NOR catalog: explicit clean install, read-only mount, reboot, interrupted replacements, freeze persistence and CRC rejection passed");
    return 0;
}
