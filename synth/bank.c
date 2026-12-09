/* SPDX-License-Identifier: GPL-3.0-only */
#include "bank.h"
static uint32_t bank_u32(const uint8_t *p)
{
    return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;
}
uint32_t ms_bank_crc32(const uint8_t *p,size_t n)
{
    uint32_t c=UINT32_MAX;
    for(size_t i=0;i<n;++i) {
        c^=p[i];
        for(unsigned b=0;b<8;++b) c=(c>>1)^(0xEDB88320u & (0u-(c&1u)));
    }
    return ~c;
}
static int bank_inspect_kind(ms_bank_info *out,const uint8_t *data,size_t len,unsigned frozen)
{
    unsigned header=frozen?MS_FROZEN_HEADER:MS_BANK_HEADER;
    unsigned slots=frozen?MS_FROZEN_SLOTS:MS_PCM_SLOTS;
    if(!out || !data || len<header || len>UINT32_MAX) return 0;
    if(data[0]!='M'||data[1]!=(frozen?'F':'S')||data[2]!='B'||data[3]!='1' ||
       bank_u32(data+4)!=(uint32_t)len || bank_u32(data+12)!=0) return 0;
    ms_bank_info info={0};
    info.bytes=(uint32_t)len; info.crc=bank_u32(data+8);
    if(info.crc!=ms_bank_crc32(data+16,len-16)) return 0;
    uint32_t pos=header;
    for(unsigned i=0;i<slots;++i) {
        const uint8_t *p=data+16+16*i;
        ms_bank_entry e={bank_u32(p),bank_u32(p+4),bank_u32(p+8),bank_u32(p+12)};
        if(!e.frames) {
            if(e.offset||e.loop_start||e.loop_end) return 0;
            continue;
        }
        if(e.offset!=pos || e.frames>(info.bytes-pos)/2 ||
           (e.loop_end ? (e.loop_start>=e.loop_end || e.loop_end>e.frames) : e.loop_start!=0)) return 0;
        pos+=e.frames*2; info.frames+=e.frames; info.slot[i]=e;
    }
    if(pos!=info.bytes || !info.frames) return 0;
    *out=info;
    return 1;
}
int ms_bank_inspect(ms_bank_info *out,const uint8_t *data,size_t len)
{ return bank_inspect_kind(out,data,len,0); }
int ms_frozen_inspect(ms_bank_info *out,const uint8_t *data,size_t len)
{ return bank_inspect_kind(out,data,len,1); }
int ms_bank_decode(ms_bank *bank,int16_t *pcm,size_t capacity,const uint8_t *data,size_t len,uint64_t generation)
{
    ms_bank_info info;
    if(!bank||!pcm||!generation||!ms_bank_inspect(&info,data,len)||capacity<info.frames) return 0;
    ms_bank next={0}; next.generation=generation;
    size_t pos=0;
    for(unsigned i=0;i<MS_PCM_SLOTS;++i) {
        ms_bank_entry e=info.slot[i];
        if(!e.frames) continue;
        next.slot[i]=(ms_pcm_sample){pcm+pos,e.frames,e.loop_start,e.loop_end};
        const uint8_t *p=data+e.offset;
        for(uint32_t f=0;f<e.frames;++f) {
            uint32_t u=(uint32_t)p[0]|(uint32_t)p[1]<<8;
            pcm[pos++]=(int16_t)(u>=32768u?(int32_t)u-65536:(int32_t)u);
            p+=2;
        }
    }
    *bank=next;
    return 1;
}

int ms_bank_map(ms_bank *bank,const uint8_t *data,size_t len,uint64_t generation)
{
    ms_bank_info info;
    if(!bank||!generation||!ms_bank_inspect(&info,data,len)) return 0;
    ms_bank next={0}; next.generation=generation;
    for(unsigned i=0;i<MS_PCM_SLOTS;++i) {
        const ms_bank_entry e=info.slot[i];
        if(e.frames) next.slot[i]=(ms_pcm_sample){data+e.offset,e.frames,e.loop_start,e.loop_end};
    }
    *bank=next;
    return 1;
}

int ms_bank_usage(ms_source_usage *out,const ms_bank_info *info,uint32_t capacity)
{
    if(!out||!info) return 0;
    *out=(ms_source_usage){0};
    out->used=info->bytes;
    for(unsigned i=0;i<MS_PCM_SLOTS;++i) out->samples+=info->slot[i].frames!=0;
    if(info->bytes>capacity) return 0;
    out->free_bytes=capacity-info->bytes;
    return out->samples!=0;
}

int ms_universal_entry(const uint8_t *data,size_t len,unsigned i,uint32_t *pos,unsigned *slot,unsigned *shift,ms_pcm_sample *a)
{
    if(!data||!pos||!slot||!shift||!a||len<16||len>UINT32_MAX||i>=MS_SAMPLE_SLOTS||
       i>=bank_u32(data+12)||*pos>len)return 0;
    unsigned stride=ms_universal_stride(data);
    if(len<16u+stride*(i+1u))return 0;
    const uint8_t *e=data+16u+stride*i;
    if(stride==32&&!ms_name_valid((const char *)(e+16)))return 0;
    uint32_t tag=bank_u32(e),frames=bank_u32(e+4);
    unsigned pcm8=tag>>24,hz=(tag>>8)&65535u;
    if((tag&255u)>=MS_SAMPLE_SLOTS||hz<MS_MIN_RATE||hz>MS_AUDIO_RATE||pcm8>(data[3]=='4'?1u:0u)||!frames||frames>(len-*pos)/(pcm8?1u:2u))return 0;
    ms_pcm_sample next={data+*pos,frames,bank_u32(e+8),bank_u32(e+12),(uint8_t)pcm8};
    if(!ms_pcm_valid(&next))return 0;
    *slot=tag&255u;*shift=hz;*a=next;*pos+=(uint32_t)ms_pcm_bytes(&next);return 1;
}
int ms_universal_inspect(const uint8_t *data,size_t len,unsigned *count)
{
    if(!data||!count||len<16||len>UINT32_MAX||data[0]!='M'||data[1]!='S'||data[2]!='U'||(data[3]!='2'&&data[3]!='3'&&data[3]!='4')||
       bank_u32(data+4)!=len||bank_u32(data+8)!=ms_bank_crc32(data+16,len-16))return 0;
    unsigned n=bank_u32(data+12);
    unsigned stride=ms_universal_stride(data);
    if(!n||n>MS_SAMPLE_SLOTS||len<16u+stride*n)return 0;
    uint32_t pos=16u+stride*n;unsigned last=0;
    for(unsigned i=0;i<n;++i) {
        unsigned k,shift;ms_pcm_sample a;
        if(!ms_universal_entry(data,len,i,&pos,&k,&shift,&a)||(i&&k<=last))return 0;
        last=k;
    }
    if(pos!=len)return 0;
    *count=n;return 1;
}
