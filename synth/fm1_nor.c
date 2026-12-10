/* SPDX-License-Identifier: GPL-3.0-only */
/* Included after the established FM1 flash HAL and storage_hw.c.
 * Compile probe only: no write authorization, no automatic format.
 * A production build must acquire the explicit installer lock and
 * suspend audio/control mutation before enabling these callbacks. */
#include "../../synth/install_layout.h"
static ms_nor_store ms_fm1_nor;
static uint8_t ms_fm1_nor_write_authorized;
static int ms_hw_store_range(uint32_t off,unsigned n)
{
    return ms_flash_dir_range(off,n)||ms_flash_project_range(off,n)||ms_flash_wave_range(off,n)||MS_INSTALL_IN(off,n,0xfc000u,0xfe000u);
}
static int ms_hw_read(void *ctx,uint32_t off,void *p,unsigned n)
{
    (void)ctx;
    return flash_ok&&ms_hw_store_range(off,n)&&st_read(off,p,n)==0;
}
static int ms_hw_erase(void *ctx,uint32_t off)
{
    (void)ctx;
    if(!flash_ok||!ms_fm1_nor_write_authorized||(off&4095u)||!ms_hw_store_range(off,4096))return 0;
    uint32_t took,f;int rc;
    lcd_sync();f=irq_save();FL_LED_QUIET();audio_silence();
#ifdef MS_DEVICE_TEST
    ms_hw_write_gate=1;
#endif
    rc=FL_FAR(fl_erase4k_ram)(off,&took);
#ifdef MS_DEVICE_TEST
    ms_hw_write_gate=0;
#endif
    irq_restore(f);fm1_wdt_feed();return rc==0;
}
static int ms_hw_program(void *ctx,uint32_t off,const void *p,unsigned n)
{
    (void)ctx;
    if(!flash_ok||!ms_fm1_nor_write_authorized||!p||!ms_hw_store_range(off,n))return 0;
#ifdef MS_DEVICE_TEST
    const uint8_t *src=p;
    while(n){
        uint8_t page[256];unsigned k=256u-(off&255u);
        if(k>n)k=n;
        memcpy(page,src,k);lcd_sync();
        uint32_t took,f=irq_save();FL_LED_QUIET();audio_silence();
        ms_hw_write_gate=1;
        int rc=FL_FAR(fl_prog_ram)(off,page,k,&took);
        ms_hw_write_gate=0;irq_restore(f);fm1_wdt_feed();
        if(rc)return 0;
        off+=k;src+=k;n-=k;
    }
    return 1;
#else
    return 0;
#endif
}
static const void *ms_hw_map(void *ctx,uint32_t off,unsigned n)
{
    (void)ctx;
    if(!flash_ok||!ms_flash_wave_range(off,n))return 0;
    return (const void *)FL_XIP(off);
}
static int ms_hw_mount(void)
{
    /* Read-only for this build; hardware range gate also prohibits ordinary
     * store writes. No formatting on invalid/empty/legacy media. */
    if(!flash_ok)return 0;
    fl_plain_window_init();
    const ms_nor_io hal={0,ms_hw_read,ms_hw_erase,ms_hw_program,ms_hw_map};
    if(!ms_nor_init(&ms_fm1_nor,&hal))return 0;
#ifdef MS_DEVICE_TEST
    static const uint8_t ready[32]=MS_INSTALL_READY;
    uint8_t marker[32];
    if(st_read(MS_INSTALL_MARKER,marker,sizeof marker)!=0||memcmp(marker,ready,sizeof marker))return 0;
    ms_fm1_nor_write_authorized=1;
#endif
    int ok=ms_nor_mount(&ms_fm1_nor,&ms_demo_catalog,1,ms_fm1_nor_write_authorized);
    if(!ok)ms_fm1_nor_write_authorized=0;
    return ok;
}
static int ms_hw_recipe_unavailable(void *ctx,unsigned t,const ms_recipe *r,const ms_live *l,const ms_render_spec *spec)
{
    (void)ctx;(void)t;(void)r;(void)l;(void)spec;
    return 0; /* FREEZE must not proceed without durable recipe save */
}
static const ms_nor_io *ms_store_io(void){return ms_fm1_nor.mounted?&ms_fm1_nor.hal:0;}
static unsigned ms_store_authorized(void){return ms_fm1_nor_write_authorized&&ms_fm1_nor.mounted&&ms_fm1_nor.writable&&!ms_fm1_nor.fault;}
/* Two-sector preferences, same MSP2 record as emulator. */
static unsigned ms_hw_pref_current(uint32_t *seq,uint8_t out[24])
{
    unsigned best=0;*seq=0;
    for(unsigned i=0;i<2;++i){uint8_t p[24];
        if(!ms_hw_read(0,0xfc000u+i*4096u,p,sizeof p))continue;
        if(mp_get(p,4)!=0x3250534du||p[8]>2||p[9]>1||p[10]>1||(p[11]>=4&&p[11]!=MS_NONE)||p[12]>2||p[13]>3||p[14]>4||p[15]>5||p[16]>5||p[17]>1||p[18]>1||p[19]||mp_get(p+20,4)!=~mp_crc(UINT32_MAX,p,20))continue;
        uint32_t s=mp_get(p+4,4);
        if(!best||(s!=*seq&&(uint32_t)(s-*seq)<0x80000000u)){best=i+1;*seq=s;memcpy(out,p,24);}
    }return best;
}
static void ms_device_pref_changed(void)
{
#ifdef MS_DEVICE_TEST
    if(!ms_store_authorized())return;
    uint8_t old[24],b[24]={0};uint32_t seq;unsigned i=ms_hw_pref_current(&seq,old);
    mp_put(b,0x3250534du,4);mp_put(b+4,seq+1,4);
    b[8]=(uint8_t)load_get();b[9]=!!audio_out_mono;b[10]=!(ui_prefs&PREF_ACCEL_OFF);b[11]=ms_last_project;
    b[12]=menu_get(MI_LOWCUT);b[13]=menu_get(MI_HOLD);b[14]=menu_get(MI_SCROFF);b[15]=menu_get(MI_SERIAL);b[16]=menu_get(MI_USB);b[17]=cpu_get(0);b[18]=cpu_get(1);
    if(i&&!memcmp(b+8,old+8,12))return;
    mp_put(b+20,~mp_crc(UINT32_MAX,b,20),4);
    uint32_t off=i==1?0xfd000u:0xfc000u;
    if(ms_hw_erase(0,off))ms_hw_program(0,off,b,sizeof b);
#endif
}
static void ms_hw_prefs_load(void)
{
#ifdef MS_DEVICE_TEST
    uint32_t seq;uint8_t p[24];if(!ms_hw_pref_current(&seq,p))return;
    load_put(p[8]);audio_out_mono=p[9];if(p[10])ui_prefs&=(uint8_t)~PREF_ACCEL_OFF;else ui_prefs|=PREF_ACCEL_OFF;
    ms_last_project=p[11];menu_put(MI_LOWCUT,p[12]);menu_put(MI_HOLD,p[13]);menu_put(MI_SCROFF,p[14]);
    menu_put(MI_SERIAL,p[15]);menu_put(MI_USB,p[16]);cpu_put(0,p[17]);cpu_put(1,p[18]);
#endif
}
static int ms_hw_synth_init(void)
{
    int mounted=ms_hw_mount();
    if(!mounted&&!ms_catalog_init(&ms_demo_catalog,NS_UNITS,NS_UNIT_BYTES,1))return 0;
    ms_pool_init(&ms_fm1_pool,MS_NOTES,MS_READERS);ms_pool_performance_limits(&ms_fm1_pool);
    const ms_catalog_io io=ms_nor_catalog_io(&ms_fm1_nor);
    if(!ms_catalog_connect_freezer(&ms_demo_freezer,&ms_demo_catalog,&ms_fm1_pool,&ms_fm1_stream,&io,ms_hw_recipe_unavailable))return 0;
    ms_fm1_ready=1;
    ui_prefs|=PREF_RESTORE_ON;if(mounted)ms_hw_prefs_load();ms_save_refresh();
    if(mounted&&ms_last_project<MS_PROJECT_SLOTS&&ms_hw_recall(ms_last_project)==0)return 1;
    if(mounted)for(unsigned k=0;k<MS_PROJECT_SLOTS;++k)if(ms_hw_recall(k)==0)return 1;
    ms_runtime_defaults(&ms_save_scratch);
    if(mounted&&ms_demo_catalog.bank.slot[0].data){ms_save_scratch.track[0].configured=1;ms_save_scratch.track[0].recipe.osc[0]=(ms_osc_recipe){1,0,24000,65536};}
    if(!ms_project_apply(&ms_save_scratch,&ms_fm1_pool,&ms_demo_catalog)){ms_fm1_ready=0;return 0;}
    ms_runtime_sync(&ms_save_scratch);
    return 1;
}
