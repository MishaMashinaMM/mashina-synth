/* SPDX-License-Identifier: GPL-3.0-only */
#include "compact_recovery.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
enum { S=MS_FLASH_SECTOR, F=0x100000 };
static uint8_t flash[F], baseline[F], interrupted[F];
static unsigned op,cut,pattern,slot_allowed=7,deny;
static uint32_t seq_allowed=19,free_off,free_bytes;
static int read_flash(void *x,uint32_t off,void *p,unsigned n)
{(void)x;if(off>F||n>F-off)return 0;memcpy(p,flash+off,n);return 1;}
static int affected(unsigned i,unsigned n)
{
    switch(pattern){case 0:return 0;case 1:return i<n/2;case 2:return i%3==0;
        case 3:return i>=n/2;default:return 1;}
}
static int erase_flash(void *x,uint32_t off)
{
    (void)x;assert(!(off%S)&&off<=F-S);int stop=++op==cut;
    for(unsigned i=0;i<S;++i)if(!stop||affected(i,S))flash[off+i]=255;
    return !stop;
}
static int program_flash(void *x,uint32_t off,const void *p,unsigned n)
{
    (void)x;const uint8_t *b=p;assert(n&&off<=F&&n<=F-off&&(off/256)==((off+n-1)/256));
    int stop=++op==cut;
    for(unsigned i=0;i<n;++i)if(!stop||affected(i,n)){
        assert((flash[off+i]&b[i])==b[i]);flash[off+i]&=b[i];
    }
    return !stop;
}
static int allow(void *x,uint32_t seq,unsigned slot,uint32_t off,uint32_t n)
{(void)x;return !deny&&seq==seq_allowed&&slot==slot_allowed&&off>=free_off&&off-free_off<=free_bytes&&n<=free_bytes-(off-free_off);}
static ms_compact_io io={0,read_flash,erase_flash,program_flash,allow};
static void neighbors(void)
{
    assert(!memcmp(flash+MS_WAVE_LO,baseline+MS_WAVE_LO,free_off-MS_WAVE_LO));
    unsigned end=free_off+free_bytes;
    assert(!memcmp(flash+end,baseline+end,MS_WAVE_HI-end));
    assert(!memcmp(flash+MS_WAVE_TAIL_LO,baseline+MS_WAVE_TAIL_LO,MS_WAVE_TAIL_HI-MS_WAVE_TAIL_LO));
}
static void erased(void)
{for(unsigned i=0;i<free_bytes;++i)assert(flash[free_off+i]==255);}
static void recover(void)
{
    cut=0;int r=ms_compact_recover(&io,1);
    if(r==MS_COMPACT_AMBIGUOUS){/* simulated directory CRC validation: all live bytes unchanged */
        neighbors();assert(ms_compact_clear_verified(&io,1));r=MS_COMPACT_READY;
    }
    assert(r==MS_COMPACT_READY);neighbors();
}
int main(void)
{
    ms_space s;ms_extent e;ms_space_info info;uint32_t off,n;
    assert(ms_space_init(&s,MS_COMPACT_UNITS,MS_COMPACT_UNIT));
    assert(ms_space_plan(&s,0,268*1024,&info)==MS_SPACE_OK);
    assert(ms_space_plan(&s,0,268*1024+1,&info)==MS_SPACE_FRAGMENTED);
    assert(!ms_compact_extent((ms_extent){MS_COMPACT_MAIN-1,2},&off,&n));
    assert(!ms_compact_extent((ms_extent){MS_COMPACT_UNITS-1,2},&off,&n));
    assert(ms_compact_extent((ms_extent){MS_COMPACT_UNITS-1,1},&off,&n)&&off==MS_COMPACT_SCRATCH-16&&n==16);
    for(unsigned i=0;i<64;++i)assert(ms_space_reserve(&s,i,336,&e)&&e.count==21);
    assert(ms_space_valid(&s));
    assert(ms_space_plan(&s,0,337,&info)==MS_SPACE_OK&&info.free_now==MS_COMPACT_UNITS-64*21&&info.required==22);
    assert(!ms_space_restore(&s,0,s.track[1]));
    memset(baseline,255,sizeof baseline);
    for(unsigned i=MS_WAVE_LO;i<MS_WAVE_HI;++i)baseline[i]=(uint8_t)(i*41u+(i>>4)*13u);
    for(unsigned i=MS_WAVE_TAIL_LO;i<MS_WAVE_TAIL_HI;++i)baseline[i]=(uint8_t)i;
    unsigned cases=0,rcases=0;
    const ms_extent examples[]={{21,22},{250,32},{250,300},{256,256},{0,1},{MS_COMPACT_MAIN-1,1}};
    for(unsigned k=0;k<sizeof examples/sizeof *examples;++k){
        e=examples[k];assert(ms_compact_extent(e,&free_off,&free_bytes));
        memcpy(flash,baseline,F);op=cut=0;
        assert(ms_compact_prepare(&io,e,7,19));neighbors();erased();
        unsigned ops=op;
        for(unsigned p=0;p<5;++p)for(unsigned c=1;c<=ops;++c){
            memcpy(flash,baseline,F);op=0;cut=c;pattern=p;
            assert(!ms_compact_prepare(&io,e,7,19));cut=0;
            unsigned before=op;int ro=ms_compact_recover(&io,0);
            assert(op==before&&(ro==MS_COMPACT_READY||ro==MS_COMPACT_PENDING||ro==MS_COMPACT_AMBIGUOUS));
            memcpy(interrupted,flash,F);op=0;recover();unsigned rops=op;
            assert(ms_compact_prepare(&io,e,7,19));neighbors();erased();++cases;
            if(ro==MS_COMPACT_PENDING){
                for(unsigned rc=1;rc<=rops;++rc){
                    memcpy(flash,interrupted,F);op=0;cut=rc;pattern=(rc+p)%5;
                    (void)ms_compact_recover(&io,1);recover();++rcases;
                }
            }
        }
    }
    memcpy(flash,baseline,F);op=cut=0;deny=1;
    assert(!ms_compact_prepare(&io,e,7,19)&&!op);deny=0;
    assert(!ms_compact_prepare(&io,e,7,20)&&!op);
    memset(flash+free_off,255,free_bytes);op=0;
    assert(ms_compact_prepare(&io,e,7,19)&&!op);
    neighbors();
    printf("Compact C allocator and NOR recovery: %u mutation cuts, %u repeated recovery cuts passed\n",cases,rcases);
    return 0;
}
