/* SPDX-License-Identifier: GPL-3.0-only
 * Six-track partition: minimize the larger estimated core workload.
 * Core 1 already owns the shared FX job. Every track remains on one
 * core, preserving voice/track-local state and the existing mixer join.
 * 8+8 subset sums, <=64 comparisons; no shared mutable scratch.
 */
static uint32_t studio_track_split(const uint32_t cost[6],uint32_t fx,
                                   uint32_t previous)
{
    uint32_t l[8]={0},r[8]={0},active=0,total=0;
    for(unsigned i=0;i<6;++i){
        total+=cost[i];
        if(cost[i])active|=1u<<i;
    }
    for(unsigned i=1;i<8;++i){
        l[i]=(i&1u?cost[0]:0)+(i&2u?cost[1]:0)+(i&4u?cost[2]:0);
        r[i]=(i&1u?cost[3]:0)+(i&2u?cost[4]:0)+(i&4u?cost[5]:0);
    }
    uint32_t best=0,peak=fx>total?fx:total;
    previous&=active;
    for(unsigned a=0;a<8;++a)for(unsigned b=0;b<8;++b){
        uint32_t mask=a|(b<<3);
        if(mask&~active)continue;
        uint32_t c1=l[a]+r[b],c0=total-c1;
        c1+=fx;
        uint32_t p=c0>c1?c0:c1;
        if(p<peak || (p==peak && mask==previous)){
            peak=p;best=mask;
        }
    }
    return best;
}
