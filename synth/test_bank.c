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
    assert(argc==4);
    FILE *f=fopen(argv[1],"rb"); assert(f);
    assert(fread(blob,1,sizeof blob,f)==sizeof blob && fgetc(f)==EOF); fclose(f);
    assert(ms_bank_crc32((const uint8_t *)"123456789",9)==0xcbf43926u);
    ms_bank_info info; ms_bank b={0};
    int16_t pcm[4]={0};
    assert(ms_bank_inspect(&info,blob,sizeof blob));
    assert(info.frames==4 && info.slot[0].frames==2 && info.slot[7].offset==148);
    ms_source_usage usage;
    assert(ms_bank_usage(&usage,&info,200)&&usage.samples==2&&usage.used==152&&usage.free_bytes==48);
    assert(!ms_bank_usage(&usage,&info,151)&&usage.used==152);
    /* One source, no quota for empty slots: use the entire test pool. */
    uint8_t single[152]; memcpy(single,blob,sizeof single);
    memset(single+16+7*16,0,16); u32(single+20,4); seal(single,sizeof single);
    ms_bank_info one;
    assert(ms_bank_inspect(&one,single,sizeof single));
    assert(ms_bank_usage(&usage,&one,152)&&usage.samples==1&&!usage.free_bytes);
    assert(!ms_bank_decode(&b,pcm,3,blob,sizeof blob,1));
    assert(ms_bank_decode(&b,pcm,4,blob,sizeof blob,1));
    assert(ms_pcm_at(&b.slot[0],0)==-32768 && ms_pcm_at(&b.slot[0],1)==32767);
    assert(ms_pcm_at(&b.slot[7],0)==1000 && ms_pcm_at(&b.slot[7],1)==-1000);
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
    /* Deliberately unaligned map: source bytes are never cast to int16_t*. */
    uint8_t unaligned[153]; memcpy(unaligned+1,blob,sizeof blob);
    ms_bank mapped={0};
    assert(ms_bank_map(&mapped,unaligned+1,sizeof blob,3));
    assert(mapped.slot[7].data==unaligned+149);
    assert(ms_pcm_at(&mapped.slot[0],0)==-32768);
    ms_pcm_voice v,w;
    assert(ms_pcm_start(&v,&mapped.slot[7],32768));
    assert(ms_pcm_start(&w,&b.slot[7],32768));
    for(unsigned i=0;i<32;++i) assert(ms_pcm_next(&v)==ms_pcm_next(&w));
    assert(!ms_bank_map(&mapped,bad,sizeof bad,4));
    assert(mapped.generation==3);
    ms_pool_bank(&pool,&mapped);
    assert(ms_pool_note_on(&pool,0,60,127,65536));
    int32_t out[8]; assert(ms_pool_render_track(&pool,0,out,8)==1);
    ms_plan plan; ms_cache cache; int16_t frozen[2];
    assert(ms_plan_compile(&plan,&mapped,&r));
    assert(ms_freeze_root(&cache,&plan,frozen,2));
    assert(frozen[0]==1000 && frozen[1]==-1000);
    uint8_t frozen_blob[84];f=fopen(argv[2],"rb");assert(f);
    assert(fread(frozen_blob,1,sizeof frozen_blob,f)==sizeof frozen_blob&&fgetc(f)==EOF);fclose(f);
    assert(ms_frozen_inspect(&info,frozen_blob,sizeof frozen_blob)&&info.slot[3].frames==2&&info.slot[3].offset==80);
    assert(!ms_bank_inspect(&info,frozen_blob,sizeof frozen_blob));
    uint8_t universal[56];f=fopen(argv[3],"rb");assert(f);
    assert(fread(universal,1,sizeof universal,f)==sizeof universal&&fgetc(f)==EOF);fclose(f);
    unsigned count,k,shift;uint32_t pos=48;ms_pcm_sample wave;
    assert(ms_universal_inspect(universal,sizeof universal,&count)&&count==2);
    assert(ms_universal_entry(universal,sizeof universal,0,&pos,&k,&shift,&wave)&&k==0&&shift==22050&&ms_pcm_at(&wave,0)==123);
    assert(ms_universal_entry(universal,sizeof universal,1,&pos,&k,&shift,&wave)&&k==63&&shift==16000&&ms_pcm_at(&wave,1)==-456&&pos==56);
    universal[32]=0;seal(universal,sizeof universal);
    assert(!ms_universal_inspect(universal,sizeof universal,&count)); /* duplicate slot */
    puts("MSB1 validation, unaligned zero-copy playback, freeze and bank replacement passed");
    return 0;
}
