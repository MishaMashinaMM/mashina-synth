/* SPDX-License-Identifier: GPL-3.0-only */
#include <assert.h>
#include <stdio.h>
#include <stdint.h>
#include <time.h>
#include "../studio/drum22.h"

static uint64_t energy(const int32_t *x,unsigned n)
{
    uint64_t e=0;
    for(unsigned i=0;i<n;++i){
        assert(x[i]>=-65536 && x[i]<=65536);
        e+=x[i]<0?-(int64_t)x[i]:x[i];
    }
    return e;
}
int main(void)
{
    sd_kit kit;
    const unsigned notes[]={36,38,39,45,42,46,49,51,56};
    int32_t buf[32];
    printf("STUDIO percussion: %zu bytes state, %zu bytes per voice\n",sizeof kit,sizeof(sd_voice));
    assert(sizeof kit<=512);
    for(unsigned n=0;n<sizeof notes/sizeof notes[0];++n){
        sd_init(&kit);
        sd_hit(&kit,notes[n],100);
        assert(sd_busy(&kit)==1);
        uint64_t sum=0;
        for(unsigned b=0;b<SD_RATE*2/32;++b){
            memset(buf,0,sizeof buf);
            sd_render(&kit,buf,32);
            sum+=energy(buf,32);
        }
        assert(sum>0 && !sd_busy(&kit) && kit.steals==0);
        printf("note %u: energy %llu, tail cleared\n",notes[n],(unsigned long long)sum);
    }
    sd_init(&kit);
    sd_hit(&kit,46,100);
    sd_hit(&kit,42,100);
    assert(kit.chokes==1);
    for(unsigned b=0;b<4;++b){memset(buf,0,sizeof buf);sd_render(&kit,buf,32);}
    assert(sd_busy(&kit)==1);
    sd_init(&kit);
    const unsigned chord[]={36,38,39,45,46,49,51,56};
    for(unsigned i=0;i<8;++i)sd_hit(&kit,chord[i],127);
    assert(sd_busy(&kit)==8 && kit.steals==0);
    memset(buf,0,sizeof buf);
    sd_render(&kit,buf,32);
    assert(sd_busy(&kit)==8 && energy(buf,32)>0);
    sd_hit(&kit,57,127);
    assert(sd_busy(&kit)==8 && kit.steals==1);
    /* Deterministic mixed percussion workload, repeated every 128 samples.
       Do not interpret this as a native FM1 real-time measurement. */
    uint64_t sum=0;
    clock_t start=clock();
    for(unsigned b=0;b<10000;++b){
        if(!(b&3u))for(unsigned i=0;i<8;++i)sd_hit(&kit,chord[i],110);
        memset(buf,0,sizeof buf);
        sd_render(&kit,buf,32);
        sum+=energy(buf,32);
    }
    assert(sum>0);
    printf("8-slot percussion stress: host %.2f ns/internal frame, energy %llu\n",
           1e9*(double)(clock()-start)/CLOCKS_PER_SEC/320000.0,(unsigned long long)sum);
    return 0;
}
