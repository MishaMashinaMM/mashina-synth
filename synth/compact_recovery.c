/* SPDX-License-Identifier: GPL-3.0-only */
#include "compact_recovery.h"
enum { CR_PAGE=256, CR_HEADER=32, CR_MARKER=0x43504d35, CR_MAGIC=0x3552434d };
/* Freestanding FM1 compiler has no string.h. */
static int cr_different(const uint8_t *a,const uint8_t *b,unsigned n)
{while(n--)if(*a++!=*b++)return 1;return 0;}
static uint32_t cr_get32(const uint8_t *p)
{return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static void cr_put32(uint8_t *p,uint32_t v)
{for(unsigned i=0;i<4;++i)p[i]=(uint8_t)(v>>(8*i));}
static uint32_t cr_update(uint32_t c,const uint8_t *p,unsigned n)
{while(n--){c^=*p++;for(unsigned j=0;j<8;++j)c=(c>>1)^(0xedb88320u&(0u-(c&1u)));}return c;}
static int cr_good(const ms_compact_io *io)
{return io&&io->read&&io->erase&&io->program&&io->allow;}
static int cr_blank_range(const ms_compact_io *io,uint32_t off,unsigned n)
{
    uint8_t b[CR_PAGE];
    while(n){
        unsigned size=n<sizeof b?n:sizeof b;
        if(!io->read(io->ctx,off,b,size))return -1;
        for(unsigned j=0;j<size;++j)if(b[j]!=255)return 0;
        off+=size;n-=size;
    }
    return 1;
}
static int cr_blank(const ms_compact_io *io,uint32_t off)
{return cr_blank_range(io,off,MS_FLASH_SECTOR);}
static int cr_erase_checked(const ms_compact_io *io,uint32_t off)
{return io->erase(io->ctx,off)&&cr_blank(io,off)==1;}
static int cr_checksum(const ms_compact_io *io,uint32_t off,uint32_t *out)
{
    uint8_t b[CR_PAGE];uint32_t c=UINT32_MAX;
    for(unsigned p=0;p<MS_FLASH_SECTOR;p+=sizeof b){
        if(!io->read(io->ctx,off+p,b,sizeof b))return 0;
        c=cr_update(c,b,sizeof b);
    }
    *out=~c;return 1;
}
static int cr_copy_restore(const ms_compact_io *io,uint32_t off)
{
    uint8_t b[CR_PAGE],v[CR_PAGE];
    if(!cr_erase_checked(io,off))return 0;
    for(unsigned p=0;p<MS_FLASH_SECTOR;p+=sizeof b){
        if(!io->read(io->ctx,MS_COMPACT_SCRATCH+p,b,sizeof b)||
           !io->program(io->ctx,off+p,b,sizeof b)||
           !io->read(io->ctx,off+p,v,sizeof v)||cr_different(b,v,sizeof b))return 0;
    }
    return 1;
}
static int cr_permitted(const ms_compact_io *io,uint32_t seq,unsigned slot,
                     uint32_t off,uint32_t lo,uint32_t hi)
{
    return slot<MS_SAMPLE_SLOTS&&!(off%MS_FLASH_SECTOR)&&
        ms_compact_range(off,MS_FLASH_SECTOR)&&lo<hi&&hi<=MS_FLASH_SECTOR&&
        !(lo%MS_COMPACT_UNIT)&&!(hi%MS_COMPACT_UNIT)&&
        io->allow(io->ctx,seq,slot,off+lo,hi-lo);
}
int ms_compact_clear_verified(const ms_compact_io *io,unsigned auth)
{return cr_good(io)&&auth&&cr_erase_checked(io,MS_COMPACT_JOURNAL);}
int ms_compact_recover(const ms_compact_io *io,unsigned auth)
{
    uint8_t h[CR_HEADER];uint32_t crc;
    if(!cr_good(io)||!io->read(io->ctx,MS_COMPACT_JOURNAL,h,sizeof h))return MS_COMPACT_FAULT;
    int clean=cr_blank(io,MS_COMPACT_JOURNAL);
    if(clean<0)return MS_COMPACT_FAULT;
    if(clean)return MS_COMPACT_READY;
    /* A torn marker normally means no sector restoration is necessary,
     * but preserve evidence until the committed payloads are CRC-checked.
     * This also fails closed if unexpected marker corruption occurred
     * while an original sector was being restored. */
    if(cr_get32(h)!=CR_MARKER)return MS_COMPACT_AMBIGUOUS;
    if(cr_get32(h+4)!=CR_MAGIC||cr_get32(h+28)!=~cr_update(UINT32_MAX,h+4,24))
        return MS_COMPACT_AMBIGUOUS;
    uint32_t off=cr_get32(h+8),seq=cr_get32(h+12),slot=cr_get32(h+16);
    uint32_t bounds=cr_get32(h+20),lo=bounds&65535u,hi=bounds>>16;
    if(!cr_permitted(io,seq,slot,off,lo,hi))return MS_COMPACT_AMBIGUOUS;
    if(!cr_checksum(io,MS_COMPACT_SCRATCH,&crc)||crc!=cr_get32(h+24))return MS_COMPACT_FAULT;
    if(!auth)return MS_COMPACT_PENDING;
    if(!cr_copy_restore(io,off)||!ms_compact_clear_verified(io,auth))return MS_COMPACT_FAULT;
    return MS_COMPACT_READY;
}
static int cr_prepare_partial(const ms_compact_io *io,uint32_t off,unsigned lo,unsigned hi,
                           unsigned slot,uint32_t seq)
{
    uint8_t b[CR_PAGE],v[CR_PAGE],h[CR_HEADER];uint32_t crc=UINT32_MAX;
    if(!cr_erase_checked(io,MS_COMPACT_SCRATCH))return 0;
    for(unsigned p=0;p<MS_FLASH_SECTOR;p+=sizeof b){
        if(!io->read(io->ctx,off+p,b,sizeof b))return 0;
        for(unsigned i=0;i<sizeof b;++i)if(p+i>=lo&&p+i<hi)b[i]=255;
        if(!io->program(io->ctx,MS_COMPACT_SCRATCH+p,b,sizeof b)||
           !io->read(io->ctx,MS_COMPACT_SCRATCH+p,v,sizeof v)||cr_different(b,v,sizeof b))return 0;
        crc=cr_update(crc,b,sizeof b);
    }
    cr_put32(h,CR_MARKER);cr_put32(h+4,CR_MAGIC);cr_put32(h+8,off);cr_put32(h+12,seq);
    cr_put32(h+16,slot);cr_put32(h+20,lo|(hi<<16));cr_put32(h+24,~crc);
    cr_put32(h+28,~cr_update(UINT32_MAX,h+4,24));
    /* Publish marker last, after independently verified scratch bytes. */
    if(!io->program(io->ctx,MS_COMPACT_JOURNAL+4,h+4,sizeof h-4)||
       !io->read(io->ctx,MS_COMPACT_JOURNAL+4,v,sizeof h-4)||cr_different(h+4,v,sizeof h-4)||
       !io->program(io->ctx,MS_COMPACT_JOURNAL,h,4))return 0;
    /* Recovery must see a committed marker, not silently clear a failed
     * marker write and report that the still-dirty target is prepared. */
    if(!io->read(io->ctx,MS_COMPACT_JOURNAL,v,sizeof h)||cr_different(h,v,sizeof h))return 0;
    return ms_compact_recover(io,1)==MS_COMPACT_READY;
}
int ms_compact_prepare(const ms_compact_io *io,ms_extent e,unsigned slot,uint32_t seq)
{
    uint32_t off,n;
    if(!cr_good(io)||!ms_compact_extent(e,&off,&n)||slot>=MS_SAMPLE_SLOTS||
       !io->allow(io->ctx,seq,slot,off,n)||cr_blank(io,MS_COMPACT_JOURNAL)!=1)return 0;
    uint32_t end=off+n;
    for(uint32_t base=off&~(uint32_t)(MS_FLASH_SECTOR-1);base<end;base+=MS_FLASH_SECTOR){
        unsigned lo=off>base?off-base:0,hi=end-base<MS_FLASH_SECTOR?end-base:MS_FLASH_SECTOR;
        if(!cr_permitted(io,seq,slot,base,lo,hi))return 0;
        /* Blank ranges need no erase. A whole sector may be erased without
         * scratch if the committed directory owns no bytes in that sector. */
        int blank=cr_blank_range(io,base+lo,hi-lo);
        if(blank<0)return 0;
        if(blank)continue;
        if((lo==0&&hi==MS_FLASH_SECTOR)||cr_permitted(io,seq,slot,base,0,MS_FLASH_SECTOR)){
            if(!cr_erase_checked(io,base))return 0;
        }else if(!cr_prepare_partial(io,base,lo,hi,slot,seq))return 0;
    }
    return 1;
}
