/* SPDX-License-Identifier: GPL-3.0-only */
#include "space.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(void)
{
    ms_space s; ms_space_info i; ms_extent e;
    assert(ms_space_init(&s,24,4096));
    assert(ms_space_plan(&s,0,1,&i)==MS_SPACE_OK&&i.required==1&&i.free_now==24);
    assert(ms_space_reserve(&s,0,4097,&e)&&e.first==0&&e.count==2);
    assert(ms_space_reserve(&s,1,12*4096,&e)&&e.first==2);
    assert(ms_space_reserve(&s,2,4*4096,&e)&&e.first==14);
    assert(ms_space_plan(&s,3,6*4096,&i)==MS_SPACE_OK&&i.place.first==18);
    ms_space before=s;
    assert(ms_space_plan(&s,1,19*4096,&i)==MS_SPACE_FULL&&i.available==18&&i.reclaim==12);
    assert(ms_space_plan(&s,1,16*4096,&i)==MS_SPACE_FRAGMENTED&&i.largest==12);
    assert(!memcmp(&s,&before,sizeof s));
    assert(!ms_space_reserve(&s,1,1,&e));
    assert(ms_space_release(&s,1));
    assert(ms_space_reserve(&s,3,4*4096,&e)&&e.first==18); /* best fit */
    assert(!ms_space_restore(&s,1,(ms_extent){15,1}));
    assert(!ms_space_restore(&s,1,(ms_extent){UINT32_MAX,2}));
    unsigned t; assert(ms_space_move(&s,&t,&e)&&t==2&&e.first==2&&e.count==4);
    /* Simulate already verified disjoint copy + durable directory switch. */
    assert(ms_space_restore(&s,t,e));
    assert(ms_space_valid(&s));
    assert(ms_space_release(&s,3));
    assert(ms_space_plan(&s,1,18*4096,&i)==MS_SPACE_OK&&i.largest==18);
    assert(ms_space_reserve(&s,1,18*4096,&e)&&e.first==6);
    assert(ms_space_plan(&s,3,1,&i)==MS_SPACE_FULL);
    assert(ms_space_plan(&s,0,8192,&i)==MS_SPACE_OK&&i.reclaim==2);
    assert(ms_space_release(&s,0)); assert(ms_space_release(&s,1)); assert(ms_space_release(&s,2));
    assert(ms_space_reserve(&s,3,24*4096,&e)&&e.count==24);
    assert(!ms_space_init(&s,UINT32_MAX,4096));
    assert(ms_space_init(&s,UINT32_MAX,1));
    assert(ms_space_plan(&s,0,UINT32_MAX,&i)==MS_SPACE_OK&&i.place.count==UINT32_MAX);
    /* Deterministic stress: repeated varying-length replacements, ensure
     * rejection is nonmutating and every accepted allocation is disjoint. */
    assert(ms_space_init(&s,24,4096));
    uint32_t rnd=17;
    for(unsigned j=0;j<2000;++j) {
        rnd=rnd*1664525u+1013904223u;
        unsigned track=(rnd>>16)%MS_SAMPLE_SLOTS; uint32_t bytes=((rnd>>8)%100000u)+1u;
        ms_space prior=s;
        unsigned rc=ms_space_plan(&s,track,bytes,&i);
        assert(!memcmp(&s,&prior,sizeof s));
        if(rc==MS_SPACE_OK) {
            assert(ms_space_release(&s,track)&&ms_space_reserve(&s,track,bytes,&e));
            assert(e.count==i.required&&e.first==i.place.first);
        } else assert(rc==MS_SPACE_FULL||rc==MS_SPACE_FRAGMENTED);
        assert(ms_space_valid(&s));
    }
    assert(ms_space_init(&s,64,4096));
    for(unsigned k=0;k<64;++k)assert(ms_space_reserve(&s,k,2,&e)&&e.first==k);
    assert(ms_space_valid(&s)&&ms_space_plan(&s,63,4097,&i)==MS_SPACE_FULL);
    assert(ms_space_release(&s,63)&&ms_space_reserve(&s,63,4096,&e)&&e.first==63);
    puts("Dynamic sector pool: unequal extents, exact capacity, reclaim preflight, fragmentation, nonoverlap compaction proposal and full-pool single sample passed");
    return 0;
}
