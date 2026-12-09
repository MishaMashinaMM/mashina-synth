/* SPDX-License-Identifier: GPL-3.0-only */
#include "directory.h"
#include "compact_layout.h"
enum { MD_HEADER=32, MD_RECORD=24+MS_SAMPLE_NAME, MD_BODY=MS_SAMPLE_SLOTS*MD_RECORD };
#define MD_MAGIC UINT32_C(0x3444534d) /* MSD4: segmented pool and sample depth */
#define MD_COMPACT_MAGIC UINT32_C(0x3544534d) /* MSD5: compact 16-byte extents */
static int md_space(ms_space *s,unsigned compact)
{return ms_space_init(s,compact?MS_COMPACT_UNITS:MS_WAVE_SECTORS,compact?MS_COMPACT_UNIT:MS_FLASH_SECTOR);}
_Static_assert(MD_HEADER+MD_BODY<=MS_FLASH_SECTOR,"directory sector overflow");
static uint32_t md_get(const uint8_t *p)
{ return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24; }
static void md_put(uint8_t *p,uint32_t x)
{ for(unsigned i=0;i<4;++i)p[i]=(uint8_t)(x>>(8*i)); }
static uint32_t md_crc(uint32_t c,const uint8_t *p,unsigned n)
{
    while(n--) {
        c^=*p++;
        for(unsigned j=0;j<8;++j)c=(c>>1)^(0xedb88320u&(0u-(c&1u)));
    }
    return c;
}
static void md_encode(uint8_t *p,const ms_dir_entry *e)
{
    md_put(p,(uint32_t)e->first|((uint32_t)e->count<<16));
    md_put(p+4,e->frames);md_put(p+8,e->loop_start);md_put(p+12,e->loop_end);
    md_put(p+16,e->crc);md_put(p+20,e->rate|((uint32_t)e->pcm8<<16));
}
static int md_decode(ms_dir_entry *e,const uint8_t *p)
{
    uint32_t geometry=md_get(p),rate=md_get(p+20);
    if(rate>0x1ffffu)return 0;
    *e=(ms_dir_entry){(uint16_t)geometry,(uint16_t)(geometry>>16),(uint16_t)rate,
        md_get(p+4),md_get(p+8),md_get(p+12),md_get(p+16),(uint8_t)(rate>>16)};
    return 1;
}
static int md_add(ms_space *s,unsigned k,const ms_dir_entry *e)
{
    if(!e->count)return !e->first&&!e->frames&&!e->loop_start&&!e->loop_end&&!e->crc&&!e->rate&&!e->pcm8;
    if(e->pcm8>1)return 0;
    unsigned stride=e->pcm8?1u:2u;
    unsigned unit=s->sector_bytes/stride;
    if(!e->frames||e->rate<MS_MIN_RATE||e->rate>MS_AUDIO_RATE||
       e->frames>(uint32_t)e->count*unit||
       (e->loop_end?(e->loop_start>=e->loop_end||e->loop_end>e->frames):e->loop_start!=0))return 0;
    /* Canonical minimal sector extent. */
    if((e->frames-1u)/unit+1u!=e->count)return 0;
    return ms_space_restore(s,k,(ms_extent){e->first,e->count});
}
static int md_valid(const ms_directory *d,unsigned compact)
{
    ms_space s;
    if(!d||!md_space(&s,compact))return 0;
    for(unsigned k=0;k<MS_SAMPLE_SLOTS;++k)if(!md_add(&s,k,&d->slot[k])||!ms_name_valid(d->name[k])||(!d->slot[k].count&&d->name[k][0]))return 0;
    return 1;
}
/* Validate geometry and checksum without retaining two copies in RAM. */
static int md_scan(const ms_dir_io *io,uint32_t base,uint32_t *seq,ms_directory *out,unsigned compact)
{
    uint8_t h[MD_HEADER],b[MD_RECORD];
    if(!io->read(io->ctx,base,h,sizeof h))return -1;
    if(md_get(h)!=(compact?MD_COMPACT_MAGIC:MD_MAGIC)||md_get(h+8)!=MD_BODY||
       md_get(h+12)!=MS_WAVE_LO||md_get(h+16)!=MS_WAVE_HI||
       md_get(h+24)!=MS_WAVE_TAIL_LO||md_get(h+28)!=(compact?MS_COMPACT_SCRATCH:MS_WAVE_RETIRED_LO))return 0;
    uint32_t crc=md_crc(md_crc(UINT32_MAX,h,20),h+24,8);
    ms_space space;
    if(!md_space(&space,compact))return 0;
    for(unsigned k=0;k<MS_SAMPLE_SLOTS;++k) {
        ms_dir_entry e;
        if(!io->read(io->ctx,base+MD_HEADER+k*MD_RECORD,b,sizeof b))return -1;
        crc=md_crc(crc,b,sizeof b);
        if(!md_decode(&e,b)||!md_add(&space,k,&e))return 0;
        const char *name=(const char *)(b+24);
        if(!ms_name_valid(name)||(!e.count&&name[0]))return 0;
        if(out){out->slot[k]=e;ms_name_copy(out->name[k],name);}
    }
    if(~crc!=md_get(h+20))return 0;
    *seq=md_get(h+4);return 1;
}
static int md_select(const ms_dir_io *io,uint32_t *base,uint32_t *seq,unsigned compact)
{
    uint32_t a=0,b=0;
    int va=md_scan(io,MS_DIR_A,&a,0,compact),vb=md_scan(io,MS_DIR_B,&b,0,compact);
    if(va<0||vb<0)return -1; /* never erase on ambiguous I/O failure */
    if(!va&&!vb)return 0;
    if(vb&&(!va||(b!=a&&(uint32_t)(b-a)<UINT32_C(0x80000000)))) {*base=MS_DIR_B;*seq=b;}
    else {*base=MS_DIR_A;*seq=a;}
    return 1;
}
static int md_load(const ms_dir_io *io,ms_directory *d,uint32_t *seq,unsigned compact)
{
    uint32_t base;
    if(!io||!io->read||!d||!seq)return -1;
    int rc=md_select(io,&base,seq,compact);
    if(rc!=1)return rc;
    rc=md_scan(io,base,seq,d,compact);
    return rc==1?1:-1;
}
static int md_commit(const ms_dir_io *io,const ms_directory *d,unsigned initialize,uint32_t *seq,unsigned compact)
{
    uint32_t base=0,old=0;
    if(!io||!io->read||!io->erase||!io->program||!seq||!md_valid(d,compact))return 0;
    int rc=md_select(io,&base,&old,compact);
    if(rc<0||(!rc&&!initialize))return 0;
    uint32_t dest=base==MS_DIR_A?MS_DIR_B:MS_DIR_A,next=old+1u;
    uint8_t h[MD_HEADER]={0},b[MD_RECORD],verify[MD_RECORD];
    md_put(h,compact?MD_COMPACT_MAGIC:MD_MAGIC);md_put(h+4,next);md_put(h+8,MD_BODY);
    md_put(h+12,MS_WAVE_LO);md_put(h+16,MS_WAVE_HI);md_put(h+24,MS_WAVE_TAIL_LO);md_put(h+28,compact?MS_COMPACT_SCRATCH:MS_WAVE_RETIRED_LO);
    uint32_t crc=md_crc(md_crc(UINT32_MAX,h,20),h+24,8);
    if(!io->erase(io->ctx,dest))return 0;
    for(unsigned k=0;k<MS_SAMPLE_SLOTS;++k) {
        uint32_t off=dest+MD_HEADER+k*MD_RECORD;
        md_encode(b,&d->slot[k]);for(unsigned j=0;j<MS_SAMPLE_NAME;++j)b[24+j]=(uint8_t)d->name[k][j];crc=md_crc(crc,b,sizeof b);
        /* Records can straddle NOR page boundaries; physical callback
         * must split writes accordingly (the established driver does). */
        if(!io->program(io->ctx,off,b,sizeof b)||!io->read(io->ctx,off,verify,sizeof verify))return 0;
        for(unsigned j=0;j<sizeof b;++j)if(b[j]!=verify[j])return 0;
    }
    md_put(h+20,~crc);
    if(!io->program(io->ctx,dest,h,sizeof h))return 0; /* commit last */
    uint32_t got;
    if(md_scan(io,dest,&got,0,compact)!=1||got!=next)return 0;
    *seq=next;return 1;
}

/* Keep legacy entry points untouched until compact NOR mount is integrated. */
int ms_directory_valid(const ms_directory *d){return md_valid(d,0);}
int ms_directory_load(const ms_dir_io *io,ms_directory *d,uint32_t *seq){return md_load(io,d,seq,0);}
int ms_directory_commit(const ms_dir_io *io,const ms_directory *d,unsigned initialize,uint32_t *seq){return md_commit(io,d,initialize,seq,0);}
int ms_directory_valid_compact(const ms_directory *d){return md_valid(d,1);}
int ms_directory_load_compact(const ms_dir_io *io,ms_directory *d,uint32_t *seq){return md_load(io,d,seq,1);}
int ms_directory_commit_compact(const ms_dir_io *io,const ms_directory *d,unsigned initialize,uint32_t *seq){return md_commit(io,d,initialize,seq,1);}
