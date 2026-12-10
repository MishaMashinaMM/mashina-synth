/* SPDX-License-Identifier: GPL-3.0-only */
#include "project_store.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
typedef struct {uint8_t data[4*MS_FLASH_SECTOR];unsigned calls,fail;} mock_project;
static int rd(void *x,uint32_t off,void *p,unsigned n)
{mock_project *m=x;assert(ms_flash_project_range(off,n));memcpy(p,m->data+off-MS_PROJECT_A,n);return 1;}
static int er(void *x,uint32_t off)
{mock_project *m=x;assert(ms_flash_project_range(off,4096)&&!(off&4095));if(++m->calls==m->fail)return 0;memset(m->data+off-MS_PROJECT_A,255,4096);return 1;}
static int pg(void *x,uint32_t off,const void *p,unsigned n)
{mock_project *m=x;assert(ms_flash_project_range(off,n));const uint8_t *a=p;uint8_t *b=m->data+off-MS_PROJECT_A;
 unsigned lim=++m->calls==m->fail?n/2:n;for(unsigned i=0;i<lim;++i){assert((b[i]&a[i])==a[i]);b[i]&=a[i];}return lim==n;}
int main(void)
{
    static mock_project m,saved;memset(m.data,255,sizeof m.data);
    ms_nor_io io={&m,rd,er,pg,0};
    static ms_catalog c;static ms_pool p;static ms_project pr,got;
    static int16_t wave[64],wave2[64];for(unsigned i=0;i<64;++i){wave[i]=(int16_t)(i*100);wave2[i]=(int16_t)(i*200);}
    ms_pcm_sample a={wave,64,0,64},b={wave2,64,8,64};
    assert(ms_catalog_init(&c,MS_WAVE_SECTORS,4096,1));
    assert(ms_catalog_publish(&c,0,(ms_extent){0,1},&a,16000));
    assert(ms_catalog_publish(&c,63,(ms_extent){1,1},&b,11025));
    ms_pool_init(&p,24,48);ms_pool_bank(&p,&c.bank);
    ms_recipe r={0};r.osc[0]=(ms_osc_recipe){1,0,32768,65536};
    r.wave[0]=(ms_wave){0,1,1234,MS_MODE_TABLE,6};
    r.env[0]=(ms_mod_env){100,200,300,12345};r.routes=1;r.route[0]=(ms_route){MS_SOURCE_ENV,MS_MOD_GAIN,0,-12345};
    assert(ms_pool_patch(&p,0,&r,0));assert(ms_pool_select_direct(&p,0,63));
    assert(ms_pool_select_direct(&p,1,0)&&!p.part[1].configured);
    assert(ms_pool_note_on(&p,0,60,127,65536)&&ms_pool_cost(&p)==MS_FROZEN_COST);
    assert(ms_pool_note_on(&p,1,60,127,65536));
    p.part[0].pan=-12345;p.part[2].enabled=0;
    assert(ms_project_capture(&pr,&p,&c,3,1)&&pr.track[0].recipe.route[0].amount==-12345&&pr.track[0].direct_slot==63);
    pr.runtime_valid=1;pr.eq[0]=-9;pr.global[0]=135;pr.track[0].transpose=-12;pr.track[0].fine=25;pr.track[0].delay=20;pr.track[0].velocity=99;pr.track[0].fx[2]=73;
    /* A fully populated 32-row macro table fits every project slot and
     * survives each write interruption without damaging sibling records. */
    pr.track[0].arp[0]=14;pr.track[0].arp[2]=3;pr.track[0].arp[6]=1;
    pr.macro_count=MS_MACROS;
    for(unsigned i=0;i<MS_MACROS;++i){uint8_t *m=pr.macro[i];
        m[0]=(uint8_t)(24+i);if(m[0]==32||m[0]==38)m[0]=70;
        m[1]=(uint8_t)(((i%4)<<4)|(i%16));m[2]=MS_MC_HOME;m[3]=(uint8_t)(i%4);
        m[4]=(uint8_t)(i%8);m[5]=(uint8_t)i;m[6]=(uint8_t)(127-i);}
    assert(ms_project_valid(&pr));
    uint32_t seq=0;assert(ms_project_load(&io,&got,&seq)==0);
    assert(!ms_project_save(&io,&pr,0,&seq)&&!m.calls);
    assert(ms_project_save(&io,&pr,1,&seq)&&seq==1);
    assert(ms_project_load_slot(&io,1,&got,&seq)==0);
    pr.track[0].recipe.fold=100;
    assert(ms_project_save_slot(&io,1,&pr,1,&seq)&&seq==2);
    pr.track[0].recipe.fold=200;
    assert(ms_project_save_slot(&io,2,&pr,1,&seq)&&seq==1);
    pr.track[0].recipe.fold=300;
    assert(ms_project_save_slot(&io,3,&pr,1,&seq)&&seq==2);
    saved=m;
    pr.track[0].recipe.fold=1234;
    for(unsigned cut=1;cut<=62;++cut) {
        m=saved;m.calls=0;m.fail=cut;
        (void)ms_project_save(&io,&pr,1,&seq);m.fail=0;
        assert(ms_project_load(&io,&got,&seq)==1);
        assert(got.track[0].recipe.fold==0||got.track[0].recipe.fold==1234);
        assert(got.track[0].direct_slot==63&&got.track[0].pan==-12345&&got.selected==3);
        assert(got.macro_count==MS_MACROS&&!memcmp(got.macro,pr.macro,sizeof pr.macro));
        assert(!memcmp(got.track[0].arp,pr.track[0].arp,8));
        for(unsigned k=1;k<4;++k)assert(ms_project_load_slot(&io,k,&got,&seq)==1&&got.track[0].recipe.fold==100*k);
    }
    m=saved;m.calls=0;assert(ms_project_save(&io,&pr,1,&seq)&&seq==3);
    assert(ms_project_load(&io,&got,&seq)==1&&got.track[0].recipe.fold==1234);
    ms_pool_init(&p,24,48);ms_pool_bank(&p,&c.bank);
    assert(ms_project_apply(&got,&p,&c)&&p.part[0].direct_slot==63&&p.part[0].recipe.fold==1234&&p.part[0].recipe.route[0].amount==-12345);
    assert(!p.part[1].configured&&p.part[1].direct_slot==0&&!p.part[2].enabled);
    assert(ms_pool_note_on(&p,0,60,127,65536)&&ms_pool_cost(&p)==MS_FROZEN_COST);
    assert(ms_pool_select_synth(&p,0)&&p.part[0].direct_slot==MS_NONE&&p.part[0].recipe.wave[0].scan==1234);
    c.bank.sample_rate[63]=16000;
    assert(ms_project_apply(&got,&p,&c)&&p.part[0].direct_slot==63);
    c.bank.sample_rate[63]=11025;
    assert(ms_project_apply(&got,&p,&c));
    m.data[32]^=1;assert(ms_project_load(&io,&got,&seq)==1&&seq==2&&got.track[0].recipe.fold==0);
    assert(ms_project_load_slot(&io,1,&got,&seq)==1&&got.track[0].recipe.fold==100);
    assert(ms_project_load_slot(&io,3,&got,&seq)==1&&got.track[0].recipe.fold==300);
    assert(got.runtime_valid&&got.eq[0]==-9&&got.global[0]==135&&got.track[0].transpose==-12&&got.track[0].fine==25&&got.track[0].delay==20&&got.track[0].velocity==99&&got.track[0].fx[2]==73);
    unsigned mask;assert(ms_project_presence(&io,&mask)&&mask==15);
    saved=m;
    for(unsigned cut=1;cut<=62;++cut) {
        m=saved;m.calls=0;m.fail=cut;(void)ms_project_erase_slot(&io,0,1,&seq);m.fail=0;
        assert(ms_project_load_slot(&io,1,&got,&seq)==1&&got.track[0].recipe.fold==100);
        assert(ms_project_load_slot(&io,0,&got,&seq)>=0);
    }
    m=saved;m.calls=0;assert(ms_project_erase_slot(&io,0,1,&seq));assert(ms_project_erase_slot(&io,1,1,&seq));
    assert(ms_project_presence(&io,&mask)&&mask==12&&ms_project_load(&io,&got,&seq)==0);
    assert(ms_project_save(&io,&pr,1,&seq)&&ms_project_presence(&io,&mask)&&mask==13);
    assert(ms_project_load_slot(&io,0,&got,&seq)==1&&got.macro_count==MS_MACROS&&!memcmp(got.macro,pr.macro,sizeof pr.macro));
    /* Portable roundtrip is independent of NOR slot geometry. */
    static uint8_t portable[MS_PORTABLE_PROJECT_BYTES],again[MS_PORTABLE_PROJECT_BYTES];
    assert(ms_portable_encode(portable,sizeof portable,&pr,MS_PORTABLE_PROJECT,0)==sizeof portable);
    assert(portable[8]==1&&portable[15]==128); /* S01 and S64 */
    assert(ms_portable_decode(portable,sizeof portable,MS_PORTABLE_PROJECT,&got,0));
    assert(ms_portable_encode(again,sizeof again,&got,MS_PORTABLE_PROJECT,0)==sizeof again&&!memcmp(again,portable,sizeof portable));
    for(unsigned i=0;i<sizeof portable;++i){
        portable[i]^=1;
        assert(!ms_portable_decode(portable,sizeof portable,MS_PORTABLE_PROJECT,&got,0));
        portable[i]^=1;
    }
    assert(!ms_portable_decode(portable,sizeof portable-1,MS_PORTABLE_PROJECT,&got,0));
    assert(ms_portable_encode(again,sizeof again,&got,MS_PORTABLE_PROJECT,0)==sizeof again&&!memcmp(again,portable,sizeof portable));
    unsigned size=ms_portable_encode(portable,sizeof portable,&pr,MS_PORTABLE_PATCH,0);
    assert(size==MS_PORTABLE_PATCH_BYTES&&portable[8]==1&&portable[15]==0);
    int16_t pan=got.track[2].pan;unsigned channel=got.track[2].channel;
    assert(ms_portable_decode(portable,size,MS_PORTABLE_PATCH,&got,2));
    assert(got.track[2].configured&&got.track[2].recipe.fold==pr.track[0].recipe.fold);
    assert(got.track[2].pan==pan&&got.track[2].channel==channel&&got.track[2].direct_slot==MS_NONE);
    assert(got.macro_count==pr.macro_count&&!memcmp(got.macro,pr.macro,sizeof pr.macro));
    assert(got.track[0].direct_slot==63);
    assert(!ms_portable_decode(portable,size,MS_PORTABLE_PROJECT,&got,0));
    assert(ms_portable_encode(again,sizeof again,&got,MS_PORTABLE_PATCH,2)==size&&!memcmp(again,portable,size));
    puts("Portable PATCH and PROJECT byte-exact roundtrip, dependencies, corruption rejection and track isolation passed");
    puts("MSP5 four slots, all 32 CC macros, runtime fields, torn save/erase, tombstones, sibling preservation passed");
    return 0;
}
