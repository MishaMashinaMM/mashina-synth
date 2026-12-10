/* SPDX-License-Identifier: GPL-3.0-only */
/* Browser-only adapter. The same physical geometry, directory and
 * allocation code as the target, backed exclusively by the WASM NOR. */
#include "../../synth/flash_layout.h"
#define MS_WEB_EXPORT __attribute__((used,visibility("default")))
static ms_nor_store ms_web_nor;
static ms_catalog_io ms_web_io;
enum { MS_WEB_BYTES=NS_UNITS*NS_UNIT_BYTES+16+32*MS_SAMPLE_SLOTS };
static uint8_t ms_web_buffer[MS_WEB_BYTES];
static unsigned ms_web_used;
/* Browser-only device settings in two separately reserved virtual sectors.
 * No physical NOR range changes. The worklet already snapshots these. */
enum { MS_WEB_PREF_A=0xfc000, MS_WEB_PREF_B=0xfd000 };
static int ms_web_range(uint32_t off,unsigned n)
{return ms_flash_dir_range(off,n)||ms_flash_project_range(off,n)||ms_flash_wave_range(off,n)||(n&&off>=MS_WEB_PREF_A&&off<MS_WEB_PREF_B+4096u&&n<=MS_WEB_PREF_B+4096u-off);}
static int ms_web_read(void *ctx,uint32_t off,void *dst,unsigned n)
{(void)ctx;if(!ms_web_range(off,n))return 0;memcpy(dst,nor+off,n);return 1;}
static int ms_web_erase(void *ctx,uint32_t off)
{(void)ctx;if((off&4095u)||!ms_web_range(off,4096))return 0;memset(nor+off,255,4096);++web_flash_writes;return 1;}
static int ms_web_program(void *ctx,uint32_t off,const void *src,unsigned n)
{
    (void)ctx;const uint8_t *b=src;
    if(!ms_web_range(off,n)||n>256)return 0; /* logical write; NOR adapter splits page crossings */
    for(unsigned i=0;i<n;++i)if((nor[off+i]&b[i])!=b[i])return 0;
    for(unsigned i=0;i<n;++i)nor[off+i]&=b[i];
    ++web_flash_writes;return 1;
}
static const void *ms_web_map(void *ctx,uint32_t off,unsigned n)
{(void)ctx;return ms_flash_wave_range(off,n)?nor+off:0;}
static const ms_nor_io *ms_store_io(void){return ms_web_nor.mounted?&ms_web_nor.hal:0;}
static unsigned ms_store_authorized(void){return ms_web_nor.mounted;}
static unsigned ms_web_pref_current(uint32_t *seq)
{
    unsigned best=0;*seq=0;
    for(unsigned i=0;i<2;++i){uint32_t off=MS_WEB_PREF_A+i*4096u;const uint8_t *p=nor+off;
        if(mp_get(p,4)!=0x3250534du||p[8]>2||p[9]>1||p[10]>1||(p[11]>=4&&p[11]!=MS_NONE)||p[12]>2||p[13]>3||p[14]>4||p[15]>5||p[16]>5||p[17]>1||p[18]>1||p[19]||mp_get(p+20,4)!=~mp_crc(UINT32_MAX,p,20))continue;
        uint32_t s=mp_get(p+4,4);if(!best||(s!=*seq&&(uint32_t)(s-*seq)<0x80000000u)){best=i+1;*seq=s;}}
    return best;
}
static void ms_web_prefs_load(void)
{
    uint32_t seq;unsigned i=ms_web_pref_current(&seq);if(!i)return;
    const uint8_t *p=nor+MS_WEB_PREF_A+(i-1)*4096u;
    load_put(p[8]);audio_out_mono=p[9];if(p[10])ui_prefs&=(uint8_t)~PREF_ACCEL_OFF;else ui_prefs|=PREF_ACCEL_OFF;
    ms_last_project=p[11];menu_put(MI_LOWCUT,p[12]);menu_put(MI_HOLD,p[13]);menu_put(MI_SCROFF,p[14]);
    menu_put(MI_SERIAL,p[15]);menu_put(MI_USB,p[16]);cpu_put(0,p[17]);cpu_put(1,p[18]);
}
static void ms_device_pref_changed(void)
{
    uint32_t seq;unsigned i=ms_web_pref_current(&seq),off=i==1?MS_WEB_PREF_B:MS_WEB_PREF_A;
    uint8_t b[24]={0};mp_put(b,0x3250534du,4);mp_put(b+4,seq+1,4);
    b[8]=(uint8_t)load_get();b[9]=!!audio_out_mono;b[10]=!(ui_prefs&PREF_ACCEL_OFF);b[11]=ms_last_project;
    b[12]=menu_get(MI_LOWCUT);b[13]=menu_get(MI_HOLD);b[14]=menu_get(MI_SCROFF);b[15]=menu_get(MI_SERIAL);b[16]=menu_get(MI_USB);b[17]=cpu_get(0);b[18]=cpu_get(1);
    if(i&&!memcmp(b+8,nor+MS_WEB_PREF_A+(i-1)*4096u+8,12))return;
    mp_put(b+20,~mp_crc(UINT32_MAX,b,20),4);
    if(ms_web_erase(0,off))ms_web_program(0,off,b,sizeof b);
}
static int ms_web_no_recipe(void *ctx,unsigned t,const ms_recipe *r,const ms_live *l,const ms_render_spec *s)
{(void)ctx;(void)t;(void)r;(void)l;(void)s;return 0;}
#include "synth_factory_pcm.h"
static int ms_web_starters(void)
{
    /* User-supplied S01 BASS/S02 LEAD; S03–S16 unchanged generated fixtures.
     * All use the ordinary import path, no migration of existing saves. */
    static int16_t pcm[4096];
    static const char *const names[]={"BASS","LEAD","SAW","SQUARE","HARMONIC 1","HARMONIC 2","HARMONIC 3","HARMONIC 4","WHITE NOISE","PINK NOISE","TABLE 1","TABLE 2","PLUCK","STRIKE","GRAIN 1","GRAIN 2"};
    uint32_t rng=0x91f23ba1u;
    for(unsigned k=0;k<16;++k) {
        unsigned n=k<8?168:k<10?2048:k<12?1024:4096;
        unsigned rate=k<8?44100:k<12?22050:16000;
        unsigned loop=k<12?n:0;
        double pink=0;
        for(unsigned i=0;i<n;++i) {
            double p=6.283185307179586*(double)i/(k>=10&&k<12?128.0:168.0);
            double x=0,t=(double)i/rate;
            rng=rng*1664525u+1013904223u;
            double noise=(double)(rng>>16)/32767.5-1.0;
            switch(k) {
            case 0:x=sin(p);break;
            case 1:x=2.0/3.141592653589793*asin(sin(p));break;
            case 2:x=2.0*(double)i/n-1.0;break;
            case 3:x=i<n/2?1.0:-1.0;break;
            case 4:x=.65*sin(p)+.35*sin(2*p);break;
            case 5:x=.5*sin(p)+.3*sin(3*p)+.2*sin(5*p);break;
            case 6:x=.6*sin(p)+.4*sin(7*p);break;
            case 7:x=sin(p+1.8*sin(2*p));break;
            case 8:x=noise;break;
            case 9:pink=.85*pink+.15*noise;x=pink*2.0;break;
            case 10:x=(1.0-(i/128)/7.0)*sin(p)+(i/128)/7.0*sin(3*p);break;
            case 11:x=sin(p+((i/128)/7.0)*3*sin(2*p));break;
            case 12:x=exp(-10*t)*(.65*sin(1643.84*t)+.25*sin(3287.68*t)+.1*sin(6575.36*t));break;
            case 13:x=exp(-13*t)*(.65*sin(1643.84*t)+.2*sin(4120*t)+.15*sin(6600*t));break;
            case 14:x=.6*sin(1643.84*t+3*sin(34*t))+.3*noise;break;
            default:x=.5*sin(1030*t)+.25*sin(2100*t+4*sin(89*t))+.15*noise;break;
            }
            if(k>=12){double fade=(double)(n-i)/128.0;if(fade<1)x*=fade;if(i<32)x*=i/32.0;}
            if(x>1)x=1;if(x< -1)x=-1;pcm[i]=(int16_t)(x*24000);
        }
        ms_pcm_sample a={pcm,n,0,loop};
        if(k<2){a=(ms_pcm_sample){k?ms_factory_lead:ms_factory_bass,11036,0,0,1};rate=11025;}
        ms_name_copy(ms_demo_catalog.next_name,names[k]);
        if(!ms_catalog_import(&ms_demo_catalog,&ms_fm1_pool,&ms_fm1_stream,k,&a,rate,&ms_web_io,1))return 0;
        ms_name_copy(ms_demo_catalog.next_name,0);
    }
    return 1;
}
static void ms_web_init(void)
{
    const ms_nor_io hal={0,ms_web_read,ms_web_erase,ms_web_program,ms_web_map};
    if(!ms_nor_init(&ms_web_nor,&hal))return;
    unsigned fresh=1;
    for(uint32_t i=MS_DIR_A;i<MS_PROJECT_A;++i)if(nor[i]!=255){fresh=0;break;}
    if(fresh&&!ms_nor_clean_install(&ms_web_nor,1))return;
    if(!ms_nor_mount(&ms_web_nor,&ms_demo_catalog,1,1))return;
    ms_pool_init(&ms_fm1_pool,MS_NOTES,MS_READERS);
    ms_pool_performance_limits(&ms_fm1_pool);
    ms_web_io=ms_nor_catalog_io(&ms_web_nor);
    if(!ms_catalog_connect_freezer(&ms_demo_freezer,&ms_demo_catalog,&ms_fm1_pool,&ms_fm1_stream,&ms_web_io,ms_web_no_recipe))return;
    if(fresh&&!ms_web_starters())return;
    for(unsigned t=0;t<MS_TRACKS;++t) {
        ms_recipe r={0};
        if(!t&&ms_demo_catalog.bank.slot[0].data)r.osc[0]=(ms_osc_recipe){1,0,24000,65536};
        if(!ms_pool_patch(&ms_fm1_pool,t,&r,0))return;
        ms_adsr_default(&ms_fm1_pool.part[t].adsr);
    }
    ms_fm1_ready=1;ui_prefs|=PREF_RESTORE_ON;ms_web_prefs_load();
    ms_save_refresh();
    /* Always restore the most recently saved/recalled slot, or first valid. */
    if(ms_last_project<MS_PROJECT_SLOTS&&ms_hw_recall(ms_last_project)==0)return;
    for(unsigned k=0;k<MS_PROJECT_SLOTS;++k)if(ms_hw_recall(k)==0){ms_save_slot=(uint8_t)k;break;}
}
MS_WEB_EXPORT unsigned web_synth_ready(void){return ms_fm1_ready;}
MS_WEB_EXPORT unsigned web_synth_foreground_page(void)
{
    if(ms_render_open)return ms_render_page;
    if(ms_samples_open)return ms_samples_page;
    if(ui.menu)return menu_page();
    if(cm_ui_open)return cm_pick/6u;
    if(ui.home)return home_set();
    unsigned sec=ms_ui_section();
    if(sec==MS_UI_SAVE)return ms_save_tools();
    if(sec==MS_UI_GLO||PAGES[ui.page].fam==FAM_GLO)return ms_glo_page();
    if(sec)return ms_ui_page(sec,song.sel);
    uint8_t v[16];unsigned n=nav_list(nav_sec(),v),e=nav_cur();
    for(unsigned i=0;i<n;++i)if(v[i]==e)return i;
    return 255;
}
MS_WEB_EXPORT unsigned web_synth_browser_open(void){return ms_samples_open;}
MS_WEB_EXPORT unsigned web_synth_browser_page(void){return ms_samples_page;}
MS_WEB_EXPORT unsigned web_synth_browser_selected(void){return ms_samples_selected;}
MS_WEB_EXPORT unsigned web_synth_browser_count(void){ms_samples_refresh();return ms_samples_count;}
MS_WEB_EXPORT unsigned web_synth_browser_item(unsigned i){ms_samples_refresh();return i<ms_samples_count?ms_samples_list[i]:255;}
MS_WEB_EXPORT unsigned web_synth_browser_use(unsigned k){return k<64?ms_samples_usage(k):0;}
MS_WEB_EXPORT unsigned web_synth_browser_preview(void){return ms_audition.active;}
MS_WEB_EXPORT unsigned web_synth_arp_value(unsigned t,unsigned k){return t<MS_TRACKS&&k<8?trk[t].p[ms_arp_ids[k]]:255;}
MS_WEB_EXPORT unsigned web_synth_arp_page(void){return ms_arp_page;}
MS_WEB_EXPORT unsigned web_synth_arp_held(unsigned t){return t<MS_TRACKS?trk[t].nheld:0;}
MS_WEB_EXPORT unsigned web_synth_arp_step(unsigned t){return t<MS_TRACKS?trk[t].arp_idx:0;}
MS_WEB_EXPORT unsigned web_synth_arp_note(unsigned t){return t<MS_TRACKS?trk[t].arp_note:0;}
MS_WEB_EXPORT unsigned web_synth_menu_page(void){return ui.menu==1?menu_page():255;}
MS_WEB_EXPORT unsigned web_synth_speaker_eq(void){return fx_lowcut;}
MS_WEB_EXPORT unsigned web_synth_macro_count(void){return cm_count;}
MS_WEB_EXPORT unsigned web_synth_macro_wait(void){return cm_wait;}
MS_WEB_EXPORT unsigned web_synth_macro_field(unsigned i,unsigned j){return i<cm_count&&j<7?cm_rows[i][j]:255;}
MS_WEB_EXPORT int web_synth_macro_value(unsigned t,unsigned type,unsigned id){ms_control_cell c;return ms_macro_get(t,type,id,&c)?c.value:INT32_MIN;}
MS_WEB_EXPORT unsigned web_synth_render_busy(void){return ms_fm1_stream.busy;}
MS_WEB_EXPORT unsigned web_synth_missing(unsigned t){return t<MS_TRACKS?ms_fm1_pool.part[t].plan.missing_mask:0;}
MS_WEB_EXPORT unsigned web_synth_mismatch(unsigned t){return t<MS_TRACKS?ms_fm1_pool.part[t].plan.mismatch_mask:0;}
MS_WEB_EXPORT unsigned web_synth_render_open(void){return ms_render_open;}
MS_WEB_EXPORT unsigned web_synth_render_page(void){return ms_render_page;}
MS_WEB_EXPORT unsigned web_synth_render_dest(void){return ms_render_cfg.destination;}
MS_WEB_EXPORT unsigned web_synth_render_armed(void){return ms_render_armed;}
MS_WEB_EXPORT unsigned web_synth_render_direct(unsigned t){return t<MS_TRACKS?ms_fm1_pool.part[t].direct_slot:255;}
MS_WEB_EXPORT unsigned web_synth_render_cached(unsigned t){return t<MS_TRACKS&&ms_fm1_pool.part[t].cache!=0;}
MS_WEB_EXPORT unsigned web_synth_render_revision(void){return ms_render_revision;}
MS_WEB_EXPORT int web_synth_glo_value(unsigned page,unsigned t,unsigned k){return ms_glo_value(page,t,k);}
MS_WEB_EXPORT unsigned web_synth_glo_page(void){return ms_glo_page();}
MS_WEB_EXPORT unsigned web_synth_glo_notes(unsigned t){return ms_pool_track_notes(&ms_fm1_pool,t);}
MS_WEB_EXPORT unsigned web_synth_glo_pending(void){return drum_delay_pending;}
MS_WEB_EXPORT unsigned web_synth_project_mask(void){return ms_save_mask;}
MS_WEB_EXPORT unsigned web_synth_active_project(void){return ms_active_project;}
MS_WEB_EXPORT unsigned web_synth_save_state(void){return ms_save_action;}
MS_WEB_EXPORT unsigned web_synth_osc_slot(unsigned t,unsigned k){return t<MS_TRACKS&&k<4&&ms_fm1_pool.part[t].recipe.osc[k].enabled?ms_fm1_pool.part[t].recipe.osc[k].slot:255;}
MS_WEB_EXPORT uint8_t *web_synth_buffer(void){return ms_web_buffer;}
MS_WEB_EXPORT unsigned web_synth_capacity(void){return MS_WEB_BYTES;}
MS_WEB_EXPORT unsigned web_synth_name_char(unsigned k,unsigned i){return k<64&&i<MS_SAMPLE_NAME?(uint8_t)ms_demo_catalog.name[k][i]:0;}
MS_WEB_EXPORT void web_synth_set_name_char(unsigned i,unsigned c){if(i<MS_SAMPLE_NAME-1)ms_demo_catalog.next_name[i]=(char)(c>=32&&c<=126?c:c?'_':0);}
MS_WEB_EXPORT unsigned web_synth_pool_bytes(void){return ms_demo_catalog.space.sectors*ms_demo_catalog.space.sector_bytes;}
MS_WEB_EXPORT unsigned web_synth_allocation_unit(void){return ms_demo_catalog.space.sector_bytes;}
MS_WEB_EXPORT unsigned web_synth_slot(unsigned k,unsigned field)
{
    if(!ms_fm1_ready||k>=64)return 0;
    const ms_pcm_sample *a=&ms_demo_catalog.bank.slot[k];
    switch(field){
    case 0:return a->frames;case 1:return ms_demo_catalog.bank.sample_rate[k];
    case 2:return a->loop_start;case 3:return a->loop_end;
    case 4:return ms_demo_catalog.space.track[k].count*ms_demo_catalog.space.sector_bytes;
    case 5:return catalog_locked(&ms_demo_catalog,&ms_fm1_pool,&ms_fm1_stream,k);
    case 6:return a->pcm8?8:16;
    default:return 0;}
}
MS_WEB_EXPORT unsigned web_synth_import_format(unsigned k,unsigned frames,unsigned rate,unsigned lo,unsigned hi,unsigned depth)
{
    if(!ms_fm1_ready||k>=64||!frames||(depth!=8&&depth!=16)||frames>MS_WEB_BYTES/(depth/8)||rate<8000||rate>44100||ms_fm1_stream.busy)return 0;
    const ms_pcm_sample a={ms_web_buffer,frames,lo,hi,(uint8_t)(depth==8)};
    ms_sample_begin();ms_demo_catalog.replacing=1;
    unsigned rc=ms_catalog_import(&ms_demo_catalog,&ms_fm1_pool,&ms_fm1_stream,k,&a,rate,&ms_web_io,1);
    ms_name_copy(ms_demo_catalog.next_name,0);ms_demo_catalog.replacing=0;rc=ms_sample_revalidate()&&rc;ms_sample_end();ms_render_invalidate();return rc;
}
MS_WEB_EXPORT unsigned web_synth_import(unsigned k,unsigned frames,unsigned rate,unsigned lo,unsigned hi)
{return web_synth_import_format(k,frames,rate,lo,hi,16);}
MS_WEB_EXPORT unsigned web_synth_delete(unsigned k)
{
    if(!ms_fm1_ready||k>=64||ms_fm1_stream.busy)return 0;
    ms_sample_begin();ms_demo_catalog.replacing=1;
    unsigned rc=ms_web_io.invalidate(ms_web_io.ctx,k)&&ms_catalog_invalidate(&ms_demo_catalog,&ms_fm1_pool,&ms_fm1_stream,k);
    ms_demo_catalog.replacing=0;rc=ms_sample_revalidate()&&rc;ms_sample_end();ms_render_invalidate();return rc;
}
MS_WEB_EXPORT unsigned web_synth_import_bank(unsigned n)
{
    if(!ms_fm1_ready||n>MS_WEB_BYTES||ms_fm1_stream.busy)return 0;
    uint64_t done=0;ms_sample_begin();ms_demo_catalog.replacing=1;
    unsigned rc=ms_catalog_import_bank(&ms_demo_catalog,&ms_fm1_pool,&ms_fm1_stream,ms_web_buffer,n,&ms_web_io,1,&done);
    ms_demo_catalog.replacing=0;rc=ms_sample_revalidate()&&rc;ms_sample_end();ms_render_invalidate();return rc;
}
static int ms_web_sink(void *ctx,const uint8_t *p,size_t n)
{(void)ctx;if(n>MS_WEB_BYTES-ms_web_used)return 0;memcpy(ms_web_buffer+ms_web_used,p,n);ms_web_used+=(unsigned)n;return 1;}
MS_WEB_EXPORT unsigned web_synth_export(void)
{ms_web_used=0;return ms_fm1_ready&&!ms_fm1_stream.busy&&ms_catalog_export(&ms_demo_catalog,0,ms_web_sink,0)?ms_web_used:0;}
MS_WEB_EXPORT unsigned web_synth_audition(unsigned k)
{
    if(!ms_fm1_ready||k>=64)return 0;
    const ms_pcm_sample *a=&ms_demo_catalog.bank.slot[k];
    if(!ms_pcm_valid(a)||ms_pcm_bytes(a)>MS_WEB_BYTES)return 0;
    memcpy(ms_web_buffer,a->data,ms_pcm_bytes(a));return a->frames;
}

/* Portable resource transfers reuse the browser transfer buffer and the
 * existing project scratch. No additional physical write authorization. */
MS_WEB_EXPORT unsigned web_synth_resource_export(unsigned kind,unsigned source)
{
    if(!ms_fm1_ready||ms_fm1_stream.busy)return 0;
    if(kind==MS_PORTABLE_PROJECT&&source<MS_PROJECT_SLOTS){
        const ms_nor_io *io=ms_store_io();uint32_t seq;
        if(!io||ms_project_load_slot(io,source,&ms_save_scratch,&seq)!=1)return 0;
    }else if((kind==MS_PORTABLE_PROJECT&&source==MS_PROJECT_SLOTS)||
             (kind==MS_PORTABLE_PATCH&&source<MS_TRACKS)){
        if(!ms_runtime_capture(&ms_save_scratch))return 0;
    }else return 0;
    return ms_portable_encode(ms_web_buffer,sizeof ms_web_buffer,&ms_save_scratch,kind,source);
}
MS_WEB_EXPORT unsigned web_synth_resource_import(unsigned kind,unsigned dest,unsigned n)
{
    if(!ms_fm1_ready||ms_fm1_stream.busy||n>sizeof ms_web_buffer)return 0;
    if(kind==MS_PORTABLE_PATCH){
        if(dest>=MS_TRACKS||!ms_runtime_capture(&ms_save_scratch)||
           !ms_portable_decode(ms_web_buffer,n,kind,&ms_save_scratch,dest)||
           !ms_runtime_preflight(&ms_save_scratch))return 0;
        ms_sample_begin();uint32_t irq=irq_save();
        int ok=ms_project_track_apply_prechecked(&ms_save_scratch.track[dest],&ms_fm1_pool,dest);
        irq_restore(irq);ms_sample_end();ms_ui_return_redraw();return ok;
    }
    if(kind!=MS_PORTABLE_PROJECT||dest>=MS_PROJECT_SLOTS||!ms_store_authorized())return 0;
    const ms_nor_io *io=ms_store_io();uint32_t seq;
    if(!io||!ms_portable_decode(ms_web_buffer,n,kind,&ms_save_scratch,0)||
       !ms_runtime_preflight(&ms_save_scratch))return 0;
    /* Import is a saved-slot operation, not a recall. Never autosave the
     * current working project or alter last-active preference implicitly. */
    uint32_t irq=irq_save();ms_runtime_stop_all();irq_restore(irq);
    int ok=ms_project_save_slot(io,dest,&ms_save_scratch,1,&seq);
    ms_save_refresh();ms_ui_return_redraw();return ok;
}
MS_WEB_EXPORT unsigned web_synth_resource_load(unsigned slot)
{
    return slot<MS_PROJECT_SLOTS&&ms_hw_recall(slot)==0;
}

/* Complete collection staging: these entry points exist ONLY in the browser
 * adapter. The worklet uses a separate WASM instance, never the live one. */
MS_WEB_EXPORT unsigned web_synth_backup_order(unsigned k)
{
    if(k>=MS_SAMPLE_SLOTS||!ms_demo_catalog.space.track[k].count)return 255;
    unsigned first=ms_demo_catalog.space.track[k].first;
    /* Smallest physical segment first, then the middle, then the largest.
     * Starting from empty, best-fit can reproduce any valid partition. */
    return first>=MS_COMPACT_MAIN+MS_COMPACT_TAIL?0:first>=MS_COMPACT_MAIN?1:2;
}
MS_WEB_EXPORT unsigned web_synth_backup_last(void){return ms_last_project;}
MS_WEB_EXPORT unsigned web_synth_backup_pref(unsigned k)
{
    switch(k){
    case 0:return load_get();case 1:return !!audio_out_mono;
    case 2:return !(ui_prefs&PREF_ACCEL_OFF);
    case 3:return menu_get(MI_LOWCUT);case 4:return menu_get(MI_HOLD);
    case 5:return menu_get(MI_SCROFF);case 6:return menu_get(MI_SERIAL);
    case 7:return menu_get(MI_USB);case 8:return cpu_get(0);case 9:return cpu_get(1);
    default:return 255;}
}
MS_WEB_EXPORT unsigned web_synth_backup_reset(void)
{
    if(!ms_fm1_ready||ms_fm1_stream.busy)return 0;
    ms_sample_begin();
    int ok=ms_nor_clean_install(&ms_web_nor,1)&&
        ms_nor_mount(&ms_web_nor,&ms_demo_catalog,ms_fm1_pool.generation+1,1);
    if(ok){
        ms_pool_bank(&ms_fm1_pool,&ms_demo_catalog.bank);
        ms_web_io=ms_nor_catalog_io(&ms_web_nor);
        ms_runtime_defaults(&ms_save_scratch);
        ok=ms_project_apply_prechecked(&ms_save_scratch,&ms_fm1_pool,&ms_demo_catalog);
        if(ok)ms_runtime_sync(&ms_save_scratch);
    }
    ms_sample_end();ms_active_project=ms_last_project=MS_NONE;
    ms_save_refresh();return ok;
}
MS_WEB_EXPORT unsigned web_synth_backup_finish(unsigned active,unsigned last,unsigned n)
{
    static const uint8_t limits[10]={2,1,1,2,3,4,5,5,1,1};
    if(!ms_fm1_ready||ms_fm1_stream.busy||n!=MS_PORTABLE_PROJECT_BYTES+10||
       (active!=MS_NONE&&(active>=4||!(ms_save_mask&(1u<<active))))||
       (last!=MS_NONE&&(last>=4||!(ms_save_mask&(1u<<last)))))return 0;
    const uint8_t *b=ms_web_buffer+MS_PORTABLE_PROJECT_BYTES;
    for(unsigned k=0;k<10;++k)if(b[k]>limits[k])return 0;
    if(!ms_portable_decode(ms_web_buffer,MS_PORTABLE_PROJECT_BYTES,MS_PORTABLE_PROJECT,&ms_save_scratch,0)||
       !ms_runtime_preflight(&ms_save_scratch)||!ms_runtime_apply(&ms_save_scratch))return 0;
    load_put(b[0]);audio_out_mono=b[1];
    if(b[2])ui_prefs&=(uint8_t)~PREF_ACCEL_OFF;else ui_prefs|=PREF_ACCEL_OFF;
    menu_put(MI_LOWCUT,b[3]);menu_put(MI_HOLD,b[4]);menu_put(MI_SCROFF,b[5]);
    menu_put(MI_SERIAL,b[6]);menu_put(MI_USB,b[7]);cpu_put(0,b[8]);cpu_put(1,b[9]);
    ms_active_project=(uint8_t)active;ms_last_project=(uint8_t)last;
    ms_save_slot=(uint8_t)(active<4?active:0);ms_device_pref_changed();
    ms_ui_return_redraw();return 1;
}
