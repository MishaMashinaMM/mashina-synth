/* SPDX-License-Identifier: GPL-3.0-only */
#include "compact_recovery.h"
#include <string.h>
enum { CR_PAGE=256, CR_HEADER=32, CR_MARKER=0x43504d35, CR_MAGIC=0x3552434d };
static uint32_t get32(const uint8_t *p)
{return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static void put32(uint8_t *p,uint32_t v)
{for(unsigned i=0;i<4;++i)p[i]=(uint8_t)(v>>(8*i));}
static uint32_t update(uint32_t c,const uint8_t *p,unsigned n)
{while(n--){c^=*p++;for(unsigned j=0;j<8;++j)c=(c>>1)^(0xedb88320u&(0u-(c&1u)));}return c;}
static int good(const ms_compact_io *io)
{return io&&io->read&&io->erase&&io->program&&io->allow;}
static int blank(const ms_compact_io *io,uint32_t off)
{
    uint8_t b[CR_PAGE];
    for(unsigned p=0;p<MS_FLASH_SECTOR;p+=sizeof b){
        if(!io->read(io->ctx,off+p,b,sizeof b))return -1;
        for(unsigned j=0;j<sizeof b;++j)if(b[j]!=255)return 0;
    }
    return 1;
}
static int erase_checked(const ms_compact_io *io,uint32_t off)
{return io->erase(io->ctx,off)&&blank(io,off)==1;}
static int checksum(const ms_compact_io *io,uint32_t off,uint32_t *out)
{
    uint8_t b[CR_PAGE];uint32_t c=UINT32_MAX;
    for(unsigned p=0;p<MS_FLASH_SECTOR;p+=sizeof b){
        if(!io->read(io->ctx,off+p,b,sizeof b))return 0;
        c=update(c,b,sizeof b);
    }
    *out=~c;return 1;
}
static int copy_restore(const ms_compact_io *io,uint32_t off)
{
    uint8_t b[CR_PAGE],v[CR_PAGE];
    if(!erase_checked(io,off))return 0;
    for(unsigned p=0;p<MS_FLASH_SECTOR;p+=sizeof b){
        if(!io->read(io->ctx,MS_COMPACT_SCRATCH+p,b,sizeof b)||
           !io->program(io->ctx,off+p,b,sizeof b)||
           !io->read(io->ctx,off+p,v,sizeof v)||memcmp(b,v,sizeof b))return 0;
    }
    return 1;
}
static int permitted(const ms_compact_io *io,uint32_t seq,unsigned slot,
                     uint32_t off,uint32_t lo,uint32_t hi)
{
    return slot<MS_SAMPLE_SLOTS&&!(off%MS_FLASH_SECTOR)&&
        ms_compact_range(off,MS_FLASH_SECTOR)&&lo<hi&&hi<=MS_FLASH_SECTOR&&
        !(lo%MS_COMPACT_UNIT)&&!(hi%MS_COMPACT_UNIT)&&
        io->allow(io->ctx,seq,slot,off+lo,hi-lo);
}
int ms_compact_clear_verified(const ms_compact_io *io,unsigned auth)
{return good(io)&&auth&&erase_checked(io,MS_COMPACT_JOURNAL);}
int ms_compact_recover(const ms_compact_io *io,unsigned auth)
{
    uint8_t h[CR_HEADER];uint32_t crc;
    if(!good(io)||!io->read(io->ctx,MS_COMPACT_JOURNAL,h,sizeof h))return MS_COMPACT_FAULT;
    int clean=blank(io,MS_COMPACT_JOURNAL);
    if(clean<0)return MS_COMPACT_FAULT;
    if(clean)return MS_COMPACT_READY;
    /* A missing exact final marker means either a pre-commit interruption
     * or interrupted journal erase after verified restore. */
    if(get32(h)!=CR_MARKER){
        if(!auth)return MS_COMPACT_PENDING;
        return ms_compact_clear_verified(io,auth)?MS_COMPACT_READY:MS_COMPACT_FAULT;
    }
    if(get32(h+4)!=CR_MAGIC||get32(h+28)!=~update(UINT32_MAX,h+4,24))
        return MS_COMPACT_AMBIGUOUS;
    uint32_t off=get32(h+8),seq=get32(h+12),slot=get32(h+16);
    uint32_t bounds=get32(h+20),lo=bounds&65535u,hi=bounds>>16;
    if(!permitted(io,seq,slot,off,lo,hi))return MS_COMPACT_AMBIGUOUS;
    if(!checksum(io,MS_COMPACT_SCRATCH,&crc)||crc!=get32(h+24))return MS_COMPACT_FAULT;
    if(!auth)return MS_COMPACT_PENDING;
    if(!copy_restore(io,off)||!ms_compact_clear_verified(io,auth))return MS_COMPACT_FAULT;
    return MS_COMPACT_READY;
}
static int prepare_partial(const ms_compact_io *io,uint32_t off,unsigned lo,unsigned hi,
                           unsigned slot,uint32_t seq)
{
    uint8_t b[CR_PAGE],v[CR_PAGE],h[CR_HEADER];uint32_t crc=UINT32_MAX;
    if(!erase_checked(io,MS_COMPACT_SCRATCH))return 0;
    for(unsigned p=0;p<MS_FLASH_SECTOR;p+=sizeof b){
        if(!io->read(io->ctx,off+p,b,sizeof b))return 0;
        for(unsigned i=0;i<sizeof b;++i)if(p+i>=lo&&p+i<hi)b[i]=255;
        if(!io->program(io->ctx,MS_COMPACT_SCRATCH+p,b,sizeof b)||
           !io->read(io->ctx,MS_COMPACT_SCRATCH+p,v,sizeof v)||memcmp(b,v,sizeof b))return 0;
        crc=update(crc,b,sizeof b);
    }
    put32(h,CR_MARKER);put32(h+4,CR_MAGIC);put32(h+8,off);put32(h+12,seq);
    put32(h+16,slot);put32(h+20,lo|(hi<<16));put32(h+24,~crc);
    put32(h+28,~update(UINT32_MAX,h+4,24));
    /* Publish marker last, after independently verified scratch bytes. */
    if(!io->program(io->ctx,MS_COMPACT_JOURNAL+4,h+4,sizeof h-4)||
       !io->read(io->ctx,MS_COMPACT_JOURNAL+4,v,sizeof h-4)||memcmp(h+4,v,sizeof h-4)||
       !io->program(io->ctx,MS_COMPACT_JOURNAL,h,4))return 0;
    /* Recovery must see a committed marker, not silently clear a failed
     * marker write and report that the still-dirty target is prepared. */
    if(!io->read(io->ctx,MS_COMPACT_JOURNAL,v,sizeof h)||memcmp(h,v,sizeof h))return 0;
    return ms_compact_recover(io,1)==MS_COMPACT_READY;
}
int ms_compact_prepare(const ms_compact_io *io,ms_extent e,unsigned slot,uint32_t seq)
{
    uint32_t off,n;
    if(!good(io)||!ms_compact_extent(e,&off,&n)||slot>=MS_SAMPLE_SLOTS||
       !io->allow(io->ctx,seq,slot,off,n)||blank(io,MS_COMPACT_JOURNAL)!=1)return 0;
    uint32_t end=off+n;
    for(uint32_t base=off&~(uint32_t)(MS_FLASH_SECTOR-1);base<end;base+=MS_FLASH_SECTOR){
        unsigned lo=off>base?off-base:0,hi=end-base<MS_FLASH_SECTOR?end-base:MS_FLASH_SECTOR;
        if(!permitted(io,seq,slot,base,lo,hi))return 0;
        if(lo==0&&hi==MS_FLASH_SECTOR){if(!erase_checked(io,base))return 0;}
        else if(!prepare_partial(io,base,lo,hi,slot,seq))return 0;
    }
    return 1;
}
