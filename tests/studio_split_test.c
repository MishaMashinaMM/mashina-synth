/* SPDX-License-Identifier: GPL-3.0-only */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include "../studio/track_split.inc"

static uint32_t peak(const uint32_t cost[6],unsigned mask,uint32_t fx)
{
    uint32_t a=0,b=fx;
    for(unsigned i=0;i<6;++i){
        if(mask&(1u<<i))b+=cost[i];else a+=cost[i];
    }
    return a>b?a:b;
}
int main(void)
{
    uint32_t seed=20261213u;
    for(unsigned k=0;k<20000;++k){
        uint32_t cost[6],active=0;
        for(unsigned i=0;i<6;++i){
            seed=seed*1664525u+1013904223u;
            cost[i]=(seed>>24)%37u;
            if(cost[i])active|=1u<<i;
        }
        uint32_t fx=(seed>>16)%90u,prev=seed&63u;
        uint32_t chosen=studio_track_split(cost,fx,prev);
        assert(!(chosen&~active));
        for(unsigned mask=0;mask<64;++mask)
            assert(peak(cost,chosen,fx)<=peak(cost,mask,fx));
        if(peak(cost,chosen,fx)==peak(cost,prev&active,fx))
            assert(chosen==(prev&active));
    }
    puts("STUDIO six-track split: 20000 cases, optimal peak and stable ties");
    return 0;
}
