/* SPDX-License-Identifier: GPL-3.0-only */
/* Included after the established FM1 flash HAL and storage_hw.c.
 * Compile probe only: no write authorization, no automatic format.
 * A production build must acquire the explicit installer lock and
 * suspend audio/control mutation before enabling these callbacks. */
static ms_nor_store ms_fm1_nor;
static uint8_t ms_fm1_nor_write_authorized;
static int ms_hw_store_range(uint32_t off,unsigned n)
{
    return ms_flash_dir_range(off,n)||ms_flash_project_range(off,n)||ms_flash_wave_range(off,n);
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
    rc=FL_FAR(fl_erase4k_ram)(off,&took);
    irq_restore(f);fm1_wdt_feed();return rc==0;
}
static int ms_hw_program(void *ctx,uint32_t off,const void *p,unsigned n)
{
    (void)ctx;
    if(!flash_ok||!ms_fm1_nor_write_authorized||!p||!ms_hw_store_range(off,n))return 0;
    lcd_sync();audio_silence();int rc=fl_write(off,p,n);
    fm1_wdt_feed();return rc==0;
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
    return ms_nor_mount(&ms_fm1_nor,&ms_demo_catalog,1,0);
}
static int ms_hw_recipe_unavailable(void *ctx,unsigned t,const ms_recipe *r,const ms_live *l,const ms_render_spec *spec)
{
    (void)ctx;(void)t;(void)r;(void)l;(void)spec;
    return 0; /* FREEZE must not proceed without durable recipe save */
}
static ms_project ms_recall_scratch;
/* Apply routing/mixer in the same exclusion window as the DSP graph.
 * The legacy level scale is quantized; choose the nearest knob value. */
static void ms_hw_sync_project(const ms_project *project)
{
    song.sel=project->selected;
    ms_local_mode=project->local_all?MS_LOCAL_ALL:MS_LOCAL_SELECTED;
    for(unsigned t=0;t<MS_TRACKS;++t) {
        const ms_project_track *p=&project->track[t];
        trk[t].p[P_MUTE]=!p->enabled;
        midi_rx[t]=p->channel;
        midi_zone[t][Z_NOTE_MIN]=p->low;midi_zone[t][Z_NOTE_MAX]=p->high;
        midi_zone[t][Z_VEL_MIN]=p->vlow;midi_zone[t][Z_VEL_MAX]=p->vhigh;
        int32_t goal=(int32_t)p->volume/8,best=0,diff=INT32_MAX;
        for(unsigned i=0;i<128;++i) {
            int32_t d=(int32_t)LEVEL_Q12[i]-goal;if(d<0)d=-d;
            if(d<diff){diff=d;best=(int32_t)i;}
        }
        trk[t].p[P_LEVEL]=(int16_t)best;
        trk[t].p[P_PAN]=(int16_t)clamp(p->pan/512,-64,63);
    }
}
static int ms_hw_recall(unsigned slot)
{
    if(!ms_fm1_ready||!ms_fm1_nor.mounted||slot>=MS_PROJECT_SLOTS||ms_fm1_stream.busy)return 2;
    uint32_t seq;
    int rc=ms_project_load_slot(&ms_fm1_nor.hal,slot,&ms_recall_scratch,&seq);
    if(rc!=1||!ms_project_preflight(&ms_recall_scratch,&ms_fm1_pool,&ms_demo_catalog))return rc==0?1:2;
    /* Flash reads and waveform fingerprint validation above are not in
     * the IRQ-off section. Control loop owns all catalog mutations. */
    uint32_t irq=irq_save();
    for(unsigned i=0;i<MS_TRACKS;++i){midi_forget_track(i);ms_local_clear_track(&ms_keybed,i);}
    midi_live_split_reset();
    rc=ms_project_apply_prechecked(&ms_recall_scratch,&ms_fm1_pool,&ms_demo_catalog);
    if(rc){ms_hw_sync_project(&ms_recall_scratch);ms_active_project=(uint8_t)slot;}
    irq_restore(irq);
    return rc?0:2;
}
static int ms_hw_synth_init(void)
{
    int mounted=ms_hw_mount();
    if(!mounted&&!ms_catalog_init(&ms_demo_catalog,MS_WAVE_SECTORS,MS_FLASH_SECTOR,1))return 0;
    ms_pool_init(&ms_fm1_pool,MS_NOTES,MS_READERS);ms_pool_performance_limits(&ms_fm1_pool);
    const ms_catalog_io io=ms_nor_catalog_io(&ms_fm1_nor);
    if(!ms_catalog_connect_freezer(&ms_demo_freezer,&ms_demo_catalog,&ms_fm1_pool,&ms_fm1_stream,&io,ms_hw_recipe_unavailable))return 0;
    ms_fm1_ready=1;
    /* First valid saved slot A..D on boot, without persisting every recall. */
    if(mounted)for(unsigned k=0;k<MS_PROJECT_SLOTS;++k)if(ms_hw_recall(k)==0)return 1;
    ms_project_default(&ms_recall_scratch);
    if(!ms_project_apply(&ms_recall_scratch,&ms_fm1_pool,&ms_demo_catalog)){ms_fm1_ready=0;return 0;}
    ms_hw_sync_project(&ms_recall_scratch);
    return 1;
}
