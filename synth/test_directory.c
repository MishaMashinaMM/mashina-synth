/* SPDX-License-Identifier: GPL-3.0-only */
#include "directory.h"
#include <assert.h>
#include <string.h>
#include <stdio.h>
typedef struct {uint8_t nor[2*MS_FLASH_SECTOR];unsigned calls,fail,read_fail;} md_mock;
static int read_dir(void *x,uint32_t off,void *p,unsigned n)
{md_mock *m=x;assert(ms_flash_dir_range(off,n));if(m->read_fail)return 0;memcpy(p,m->nor+off-MS_DIR_A,n);return 1;}
static int erase_dir(void *x,uint32_t off)
{md_mock *m=x;assert(off==MS_DIR_A||off==MS_DIR_B);if(++m->calls==m->fail)return 0;memset(m->nor+off-MS_DIR_A,255,MS_FLASH_SECTOR);return 1;}
static int program_dir(void *x,uint32_t off,const void *src,unsigned n)
{md_mock *m=x;assert(ms_flash_dir_range(off,n));const uint8_t *p=src;uint8_t *q=m->nor+off-MS_DIR_A;
 unsigned limit=++m->calls==m->fail?n/2:n;for(unsigned i=0;i<limit;++i){assert((q[i]&p[i])==p[i]);q[i]&=p[i];}return limit==n;}
int main(void)
{
    static md_mock m,initial;
    memset(m.nor,255,sizeof m.nor);const ms_dir_io io={&m,read_dir,erase_dir,program_dir};
    ms_directory d={0},got={0};uint32_t seq=0;
    assert(MS_WAVE_SECTORS==78&&ms_flash_wave_range(MS_WAVE_LO,67*4096));
    assert(!ms_flash_wave_range(MS_WAVE_LO-1,1)&&!ms_flash_wave_range(MS_WAVE_HI-1,2)&&!ms_flash_wave_range(UINT32_MAX,2));
    assert(ms_flash_wave_range(MS_WAVE_TAIL_LO,8*4096)&&ms_flash_wave_range(MS_WAVE_RETIRED_LO,3*4096));
    assert(!ms_flash_wave_range(MS_WAVE_TAIL_LO,9*4096)&&!ms_flash_wave_range(MS_WAVE_RETIRED_LO,4*4096));
    ms_space space;ms_space_info info;assert(ms_space_init(&space,78,4096));
    assert(!ms_space_restore(&space,0,(ms_extent){66,2}));
    assert(ms_space_plan(&space,0,68*4096,&info)==MS_SPACE_FRAGMENTED&&info.largest==67);
    assert(ms_space_reserve(&space,0,67*4096,0));assert(ms_space_reserve(&space,1,8*4096,0));assert(ms_space_reserve(&space,2,3*4096,0));
    assert(space.track[1].first==67&&space.track[2].first==75);
    assert(!ms_directory_load(&io,&got,&seq));
    assert(!ms_directory_commit(&io,&d,0,&seq)&&!m.calls);
    d.slot[0]=(ms_dir_entry){0,2,16000,3000,100,2900,123};
    d.slot[63]=(ms_dir_entry){66,1,8000,100,0,0,456};
    ms_name_copy(d.name[0],"NAMED WAVE");
    assert(ms_directory_valid(&d)&&ms_directory_commit(&io,&d,1,&seq)&&seq==1);
    assert(ms_directory_load(&io,&got,&seq)==1&&got.slot[63].rate==8000&&got.slot[0].frames==3000);
    assert(!strcmp(got.name[0],"NAMED WAVE"));initial=m;
    d.slot[0]=(ms_dir_entry){0};ms_name_copy(d.name[0],0);
    /* Exhaustively interrupt each erase/program, including a torn header. */
    for(unsigned fail=1;fail<=66;++fail) {
        m=initial;m.calls=0;m.fail=fail;
        assert(!ms_directory_commit(&io,&d,0,&seq));
        m.fail=0;assert(ms_directory_load(&io,&got,&seq)==1&&seq==1&&got.slot[0].frames==3000);
    }
    m=initial;m.calls=0;
    assert(ms_directory_commit(&io,&d,0,&seq)&&seq==2);
    assert(ms_directory_load(&io,&got,&seq)==1&&!got.slot[0].frames);
    m.nor[MS_FLASH_SECTOR+32]^=1;
    assert(ms_directory_load(&io,&got,&seq)==1&&seq==1&&got.slot[0].frames==3000);
    d.slot[0]=(ms_dir_entry){66,1,44100,1,0,0,111};
    assert(!ms_directory_valid(&d));unsigned calls=m.calls;
    assert(!ms_directory_commit(&io,&d,0,&seq)&&m.calls==calls);
    m.read_fail=1;d.slot[0]=(ms_dir_entry){0};
    assert(ms_directory_load(&io,&got,&seq)==-1&&!ms_directory_commit(&io,&d,1,&seq)&&m.calls==calls);
    puts("67-sector layout, dual-copy directory, torn writes, CRC fallback, overlap/range and read-failure guards passed");
    return 0;
}
