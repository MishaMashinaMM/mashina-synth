/* SPDX-License-Identifier: GPL-3.0-only */
#include "space.h"
#include "flash_layout.h"
#include "compact_layout.h"
static unsigned space_boundary(const ms_space *s,unsigned i)
{if(s->sectors==MS_COMPACT_UNITS&&s->sector_bytes==MS_COMPACT_UNIT)return ms_compact_segment_end(i);
 return s->sectors==MS_WAVE_SECTORS&&s->sector_bytes==MS_FLASH_SECTOR?ms_flash_wave_segment_end(i):s->sectors;}
static int space_overlap(ms_extent a,ms_extent b)
{
    return a.count&&b.count&&a.first<b.first+b.count&&b.first<a.first+a.count;
}
int ms_space_init(ms_space *s,uint32_t sectors,uint32_t bytes)
{
    if(!s||!sectors||!bytes||sectors>UINT32_MAX/bytes) return 0;
    *s=(ms_space){0}; s->sectors=sectors; s->sector_bytes=bytes; return 1;
}
int ms_space_valid(const ms_space *s)
{
    if(!s||!s->sectors||!s->sector_bytes||s->sectors>UINT32_MAX/s->sector_bytes) return 0;
    for(unsigned i=0;i<MS_SAMPLE_SLOTS;++i) {
        ms_extent a=s->track[i];
        if(!a.count) { if(a.first) return 0; continue; }
        if(a.first>=s->sectors||a.count>space_boundary(s,a.first)-a.first) return 0;
        for(unsigned j=0;j<i;++j) if(space_overlap(a,s->track[j])) return 0;
    }
    return 1;
}
int ms_space_restore(ms_space *s,unsigned t,ms_extent e)
{
    if(!s||t>=MS_SAMPLE_SLOTS) return 0;
    ms_space next=*s; next.track[t]=e;
    if(!ms_space_valid(&next)) return 0;
    *s=next; return 1;
}
int ms_space_release(ms_space *s,unsigned t)
{
    return ms_space_restore(s,t,(ms_extent){0,0});
}
static unsigned space_sorted(const ms_space *s,unsigned skip,ms_extent *v,unsigned *idx)
{
    unsigned n=0;
    for(unsigned i=0;i<MS_SAMPLE_SLOTS;++i) if(i!=skip&&s->track[i].count) {
        unsigned j=n++;
        while(j&&v[j-1].first>s->track[i].first) {
            v[j]=v[j-1]; idx[j]=idx[j-1]; --j;
        }
        v[j]=s->track[i]; idx[j]=i;
    }
    return n;
}
unsigned ms_space_plan(const ms_space *s,unsigned t,uint32_t bytes,ms_space_info *out)
{
    if(!out) return MS_SPACE_BAD;
    *out=(ms_space_info){0};
    if(!ms_space_valid(s)||t>=MS_SAMPLE_SLOTS||!bytes) return MS_SPACE_BAD;
    out->required=1u+(bytes-1u)/s->sector_bytes;
    out->free_now=s->sectors;
    for(unsigned i=0;i<MS_SAMPLE_SLOTS;++i) out->free_now-=s->track[i].count;
    out->reclaim=s->track[t].count;
    out->available=out->free_now+out->reclaim;
    ms_extent v[MS_SAMPLE_SLOTS]; unsigned idx[MS_SAMPLE_SLOTS];
    unsigned n=space_sorted(s,t,v,idx);
    uint32_t end=0,best=UINT32_MAX;
    for(unsigned i=0;i<=n;++i) {
        uint32_t next=i<n?v[i].first:s->sectors;
        for(uint32_t begin=end;begin<next;){
            uint32_t limit=space_boundary(s,begin);if(limit>next)limit=next;
            uint32_t gap=limit-begin;
            if(gap>out->largest)out->largest=gap;
            if(gap>=out->required&&(!out->place.count||gap<best)){best=gap;out->place=(ms_extent){begin,out->required};}
            begin=limit;
        }
        if(i<n) end=v[i].first+v[i].count;
    }
    out->status=out->required>out->available?MS_SPACE_FULL:
        out->required>out->largest?MS_SPACE_FRAGMENTED:MS_SPACE_OK;
    return out->status;
}
int ms_space_reserve(ms_space *s,unsigned t,uint32_t bytes,ms_extent *e)
{
    if(!s||t>=MS_SAMPLE_SLOTS||s->track[t].count) return 0;
    ms_space_info info;
    if(ms_space_plan(s,t,bytes,&info)!=MS_SPACE_OK) return 0;
    if(!ms_space_restore(s,t,info.place)) return 0;
    if(e) *e=info.place;
    return 1;
}
int ms_space_move(const ms_space *s,unsigned *track,ms_extent *dst)
{
    if(!ms_space_valid(s)||!track||!dst) return 0;
    ms_extent v[MS_SAMPLE_SLOTS]; unsigned idx[MS_SAMPLE_SLOTS];
    unsigned n=space_sorted(s,MS_SAMPLE_SLOTS,v,idx);
    uint32_t end=0;
    for(unsigned i=0;i<n;++i) {
        for(unsigned begin=end;begin<v[i].first;){
            unsigned limit=space_boundary(s,begin);if(limit>v[i].first)limit=v[i].first;
            for(unsigned j=i;j<n;++j)if(v[j].count<=limit-begin){*track=idx[j];*dst=(ms_extent){begin,v[j].count};return 1;}
            begin=limit;
        }
        end=v[i].first+v[i].count;
    }
    return 0;
}
