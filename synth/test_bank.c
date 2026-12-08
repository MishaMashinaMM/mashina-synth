/* SPDX-License-Identifier: GPL-3.0-only */
#include "bank.h"
#include "pool.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static void u32(uint8_t *p,uint32_t x)
{
    for(unsigned i=0;i<4;++i) p[i]=(uint8_t)(x>>(i*8));
}
static void seal(uint8_t *p,size_t n) { u32(p+8,ms_bank_crc32(p+16,n-16)); }
int main(int argc,char **argv)
{
    uint8_t blob[152]={0};
    assert(argc==2);
    FILE *f=fopen(argv[1],"rb"); assert(f);
    assert(fread(blob,1,sizeof blob,f)==sizeof blob && fgetc(f)==EOF); fclose(f);
    assert(ms_bank_crc32((const uint8_t *)"123456789",9)==0xcbf43926u);
    ms_bank_info info; ms_bank b={0};
    int16_t pcm[4]={0};
    assert(ms_bank_inspect(&info,blob,sizeof blob));
    assert(info.frames==4 && info.slot[0].frames==2 && info.slot[7].offset==148);
    assert(!ms_bank_decode(&b,pcm,3,blob,sizeof blob,1));
    assert(ms_bank_decode(&b,pcm,4,blob,sizeof blob,1));
    assert(b.slot[0].data[0]==-32768 && b.slot[0].data[1]==32767);
    assert(b.slot[7].data[0]==1000 && b.slot[7].data[1]==-1000);
    assert(b.slot[7].loop_end==2 && !b.slot[1].data);
    ms_pool pool; ms_pool_init(&pool,16,16); ms_pool_bank(&pool,&b);
    ms_recipe r={0}; r.osc[0]=(ms_osc_recipe){1,7,32768,65536};
    assert(ms_pool_patch(&pool,0,&r,0));
    assert(ms_pool_note_on(&pool,0,60,127,65536));
    assert(ms_pool_notes(&pool)==1);
    uint8_t bad[sizeof blob]; memcpy(bad,blob,sizeof bad); bad[151]^=1;
    assert(!ms_bank_decode(&b,pcm,4,bad,sizeof bad,2));
    assert(b.generation==1 && pcm[3]==-1000);
    memcpy(bad,blob,sizeof bad); u32(bad+16,145); seal(bad,sizeof bad);
    assert(!ms_bank_inspect(&info,bad,sizeof bad));
    memcpy(bad,blob,sizeof bad); u32(bad+20,UINT32_MAX); seal(bad,sizeof bad);
    assert(!ms_bank_inspect(&info,bad,sizeof bad));
    memcpy(bad,blob,sizeof bad); u32(bad+16+7*16+12,3); seal(bad,sizeof bad);
    assert(!ms_bank_inspect(&info,bad,sizeof bad));
    assert(!ms_bank_inspect(&info,blob,sizeof blob-1));
    ms_pool_bank(&pool,0); /* silence before overwriting source memory */
    assert(ms_bank_decode(&b,pcm,4,blob,sizeof blob,2));
    ms_pool_bank(&pool,&b);
    assert(!ms_pool_notes(&pool)&&pool.part[0].configured);
    assert(ms_pool_note_on(&pool,0,60,127,65536));
    puts("MSB1 Python/C interoperability, corruption, bounds and bank replacement passed");
    return 0;
}
