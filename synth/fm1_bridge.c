/* SPDX-License-Identifier: GPL-3.0-only */
/* Compile-only integration harness, not a release firmware. Included after
 * core.h and engines.c in a disposable inherited checkout. */
#define MS_ENABLE_COMPACT_POOL_PROBE 1
#include "../../synth/pcm.c"
#define mul ms_engine_private_mul
#define combine ms_engine_private_combine
#include "../../synth/engine.c"
#undef combine
#undef mul
#include "../../synth/pool.c"
#include "../../synth/bank.c"
#include "../../synth/freeze.c"
#include "../../synth/freeze_slots.c"
#include "../../synth/freeze_stream.c"
#include "../../synth/space.c"
#include "../../synth/catalog.c"
#include "../../synth/directory.c"
#include "../../synth/compact_recovery.c"
#include "../../synth/nor_store.c"
#include "../../synth/project_store.c"
#include "../../synth/grain_page.c"
#include "../../synth/env_page.c"
#include "../../synth/control_pages.c"
#include "../../synth/filter_page.c"
#include "../../synth/pair_page.c"
#include "../../synth/pcm_page.c"
#include "../../synth/render_page.c"
#include "../../synth/local_keys.h"
#include "../../firmware/src/midi_rx.h"

/* Original generated test waves, no proprietary samples. Approx. C4 at FS. */
static const uint8_t ms_demo_blob[]={
    77,83,66,49,48,3,0,0,152,8,192,108,0,0,0,0,144,0,0,0,168,0,0,0,
    0,0,0,0,168,0,0,0,224,1,0,0,168,0,0,0,0,0,0,0,168,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,129,3,2,7,127,10,249,13,110,17,221,20,68,24,162,27,247,30,64,34,125,37,
    173,40,206,43,224,46,225,49,208,52,172,55,116,58,39,61,196,63,75,66,185,68,15,71,
    76,73,110,75,118,77,97,79,49,81,227,82,119,84,237,85,69,87,125,88,150,89,142,90,
    102,91,30,92,180,92,41,93,125,93,175,93,192,93,175,93,125,93,41,93,180,92,30,92,
    102,91,142,90,150,89,125,88,69,87,237,85,119,84,227,82,49,81,97,79,118,77,110,75,
    76,73,15,71,185,68,75,66,196,63,39,61,116,58,172,55,208,52,225,49,224,46,206,43,
    173,40,125,37,64,34,247,30,162,27,68,24,221,20,110,17,249,13,127,10,2,7,129,3,
    0,0,127,252,254,248,129,245,7,242,146,238,35,235,188,231,94,228,9,225,192,221,131,218,
    83,215,50,212,32,209,31,206,48,203,84,200,140,197,217,194,60,192,181,189,71,187,241,184,
    180,182,146,180,138,178,159,176,207,174,29,173,137,171,19,170,187,168,131,167,106,166,114,165,
    154,164,226,163,76,163,215,162,131,162,81,162,64,162,81,162,131,162,215,162,76,163,226,163,
    154,164,114,165,106,166,131,167,187,168,19,170,137,171,29,173,207,174,159,176,138,178,146,180,
    180,182,241,184,71,187,181,189,60,192,217,194,140,197,84,200,48,203,31,206,32,209,50,212,
    83,215,131,218,192,221,9,225,94,228,188,231,35,235,146,238,7,242,129,245,254,248,127,252,
    0,0,103,5,197,10,21,16,79,21,107,26,98,31,46,36,201,40,46,45,85,49,60,53,
    222,56,55,60,68,63,3,66,115,68,146,70,96,72,222,73,11,75,235,75,127,76,201,76,
    205,76,142,76,17,76,89,75,109,74,79,73,7,72,152,70,9,69,95,67,159,65,205,63,
    241,61,13,60,39,58,67,56,101,54,144,52,200,50,15,49,104,47,213,45,86,44,237,42,
    154,41,93,40,55,39,37,38,39,37,60,36,97,35,149,34,212,33,30,33,110,32,195,31,
    25,31,111,30,192,29,11,29,77,28,132,27,173,26,199,25,209,24,200,23,172,22,124,21,
    56,20,224,18,115,17,244,15,98,14,190,12,12,11,75,9,126,7,167,5,201,3,230,1,
    0,0,26,254,55,252,89,250,130,248,181,246,244,244,66,243,158,241,12,240,141,238,32,237,
    200,235,132,234,84,233,56,232,47,231,57,230,83,229,124,228,179,227,245,226,64,226,145,225,
    231,224,61,224,146,223,226,222,44,222,107,221,159,220,196,219,217,218,219,217,201,216,163,215,
    102,214,19,213,170,211,43,210,152,208,241,206,56,205,112,203,155,201,189,199,217,197,243,195,
    15,194,51,192,97,190,161,188,247,186,104,185,249,183,177,182,147,181,167,180,239,179,114,179,
    51,179,55,179,129,179,21,180,245,180,34,182,160,183,110,185,141,187,253,189,188,192,201,195,
    34,199,196,202,171,206,210,210,55,215,210,219,158,224,149,229,177,234,235,239,59,245,153,250,
};
static ms_catalog ms_demo_catalog;
static ms_catalog_freezer ms_demo_freezer;
static ms_pool ms_fm1_pool;
static ms_governor ms_runtime_governor;
static uint32_t ms_worker_mask;
static int32_t ms_block_audio[2][MS_TRACKS*CTL];
static unsigned ms_block_counts[2][MS_TRACKS];
static uint8_t ms_block_ready;
static void ms_fm1_worker(unsigned side,uint32_t mask,unsigned n)
{
    ms_pool_render_mask(&ms_fm1_pool,mask,ms_block_audio[side],CTL,n,ms_block_counts[side]);
}
static uint8_t ms_fm1_ready;
static volatile uint8_t ms_sample_changing;
static ms_pcm_voice ms_audition;
static uint32_t ms_audition_remaining;
static void ms_audition_stop(void){ms_audition.active=0;ms_audition_remaining=0;}
/* A dedicated raw preview reader, mixed after project effects. */
static void ms_audition_mix(int32_t *l,int32_t *r,unsigned n){
    for(unsigned i=0;i<n&&ms_audition.active&&ms_audition_remaining;++i){
        int32_t x=ms_pcm_next(&ms_audition);l[i]+=x;r[i]+=x;
        if(!--ms_audition_remaining)ms_audition_stop();
    }
}
static ms_local_keys ms_keybed;
static uint8_t ms_local_mode=MS_LOCAL_ALL;
static uint8_t ms_mute_seen;
static ms_control_pages ms_pages;
static int ms_hw_recall(unsigned slot);
static const ms_nor_io *ms_store_io(void);
static unsigned ms_store_authorized(void);
static void ms_device_pref_changed(void);
static inline uint32_t irq_save(void);
static inline void irq_restore(uint32_t);
static uint8_t ms_active_project=MS_NONE,ms_last_project=MS_NONE;
/* Shared RAM mock only; the eventual NOR layout must be audited. */
enum { MS_DEMO_SECTORS=20, MS_DEMO_SECTOR_FRAMES=128 };
static int16_t ms_demo_samples[MS_DEMO_SECTORS*MS_DEMO_SECTOR_FRAMES];
static ms_stream ms_fm1_stream;
static int ms_demo_save(void *ctx,unsigned t,const ms_recipe *r,const ms_live *l,const ms_render_spec *spec)
{ (void)ctx;(void)t;(void)r;(void)l;(void)spec;return 1; }
static int ms_demo_invalidate(void *ctx,unsigned k)
{ (void)ctx;return k<MS_SAMPLE_SLOTS; }
static int ms_demo_erase(void *ctx,unsigned k,ms_extent e)
{
    (void)ctx;(void)k;
    if(!e.count||e.first>=MS_DEMO_SECTORS||e.count>MS_DEMO_SECTORS-e.first) return 0;
    memset(ms_demo_samples+e.first*MS_DEMO_SECTOR_FRAMES,255,e.count*MS_DEMO_SECTOR_FRAMES*2u);return 1;
}
static int ms_demo_write(void *ctx,unsigned k,ms_extent e,uint32_t pos,const int16_t *data,unsigned n)
{
    (void)ctx;(void)k;unsigned cap=e.count*MS_DEMO_SECTOR_FRAMES;
    if(pos>cap||n>cap-pos) return 0;
    memcpy(ms_demo_samples+e.first*MS_DEMO_SECTOR_FRAMES+pos,data,n*2u);return 1;
}
static int ms_demo_read(void *ctx,unsigned k,ms_extent e,uint32_t pos,int16_t *data,unsigned n)
{
    (void)ctx;(void)k;unsigned cap=e.count*MS_DEMO_SECTOR_FRAMES;
    if(pos>cap||n>cap-pos) return 0;
    memcpy(data,ms_demo_samples+e.first*MS_DEMO_SECTOR_FRAMES+pos,n*2u);return 1;
}
static const void *ms_demo_map(void *ctx,unsigned k,ms_extent e)
{ (void)ctx;(void)k;return ms_demo_samples+e.first*MS_DEMO_SECTOR_FRAMES; }
static int ms_demo_commit(void *ctx,unsigned k,ms_extent e,const ms_render_record *rec)
{ (void)ctx;(void)k;return rec->frames<=e.count*MS_DEMO_SECTOR_FRAMES; }
static void ms_fm1_init(void)
{
    if (ms_fm1_ready) return;
    ms_pool_init(&ms_fm1_pool,MS_NOTES,MS_READERS);
    ms_pool_performance_limits(&ms_fm1_pool);
    if(!ms_catalog_init(&ms_demo_catalog,MS_DEMO_SECTORS,MS_DEMO_SECTOR_FRAMES*2u,1)) return;
    const ms_catalog_io io={0,ms_demo_invalidate,ms_demo_erase,ms_demo_write,ms_demo_read,ms_demo_map,ms_demo_commit};
    if(!ms_catalog_connect_freezer(&ms_demo_freezer,&ms_demo_catalog,&ms_fm1_pool,&ms_fm1_stream,&io,ms_demo_save)) return;
    ms_bank_info source;
    if(!ms_bank_inspect(&source,ms_demo_blob,sizeof ms_demo_blob)) return;
    for(unsigned i=0;i<MS_PCM_SLOTS;++i) if(source.slot[i].frames) {
        ms_bank_entry e=source.slot[i];
        ms_pcm_sample a={ms_demo_blob+e.offset,e.frames,e.loop_start,e.loop_end};
        if(!ms_catalog_import(&ms_demo_catalog,&ms_fm1_pool,&ms_fm1_stream,i,&a,0,&io,1)) return;
    }
    for (unsigned i=0;i<MS_TRACKS;++i) {
        ms_recipe r={0};
        r.osc[0]=(ms_osc_recipe){1,0,16384,65536};
        r.osc[1]=(ms_osc_recipe){1,1,16384,65536};
        r.lfo[0]=(ms_lfo){UINT32_C(1)<<24,MS_TRI};
        r.wave[0]=(ms_wave){0,2,8192,MS_MODE_TABLE,6};
        r.routes=8;
        ms_pair_default(&r);
        ms_pair_set(&r,0,0,i&1u?MS_PAIR_RING:MS_PAIR_XFADE);
        ms_pair_set(&r,0,1,18000);
        ms_pair_set(&r,1,0,32768);
        r.route[7]=(ms_route){MS_SOURCE_ENV,MS_MOD_PAIR_AMOUNT,0,10000};
        ms_filter_default(&r.filter);
        ms_filter_set(&r.filter,0,1+(int32_t)i);
        ms_filter_set(&r.filter,1,14000);
        ms_filter_set(&r.filter,2,16000);
        ms_filter_set(&r.filter,3,3000);
        ms_env_default(&r.env[0]);
        ms_env_set(&r.env[0],0,2);
        ms_env_set(&r.env[0],2,8);
        r.route[0]=(ms_route){0,MS_MOD_GAIN,0,8000};
        r.route[1]=(ms_route){0,MS_MOD_FOLD,0,5000};
        r.route[2]=(ms_route){0,MS_MOD_SCAN,0,8000};
        r.route[3]=(ms_route){MS_SOURCE_OSC+1,MS_MOD_PHASE,0,12000};
        r.route[4]=(ms_route){MS_SOURCE_ENV,MS_MOD_SCAN,0,8000};
        r.route[5]=(ms_route){MS_SOURCE_ENV,MS_MOD_CUTOFF,0,8000};
        r.route[6]=(ms_route){0,MS_MOD_RESONANCE,0,4000};
        if(!(i&1u)) {
            ms_pcm_edit_default(&r.pcm[1]);
            ms_pcm_edit_set(&r.pcm[1],0,4096);
            ms_pcm_edit_set(&r.pcm[1],2,MS_PCM_REGION_LOOP);
            ms_pcm_edit_set(&r.pcm[1],3,1);
        }
        if(i&1u) {
            r.wave[1].mode=MS_MODE_GRAIN;
            ms_grain_default(&r.grain[1]);
            ms_grain_set(&r.grain[1],0,0,7);
            ms_grain_set(&r.grain[1],0,2,8000);
            ms_grain_set(&r.grain[1],1,1,4000);
        }
        r.fold=(uint16_t)(8000+i*2000);
        if(!ms_pool_patch(&ms_fm1_pool,i,&r,0)) return;
    }
    /* Boot-time smoke harness: the device generates a new separate sample
     * from the same recipe, before audio starts. No external render required. */
    for(unsigned i=0;i<MS_TRACKS;++i) {
        const ms_render_spec spec={256u+i*128u,96,24,1,(uint16_t)(i==2?22050:i==3?11025:44100)};
        if(!ms_catalog_freeze_begin(&ms_demo_freezer,i,60+i,&spec,1)) return;
        int rc;
        do { rc=ms_stream_step(&ms_fm1_stream,&ms_fm1_pool); } while(!rc);
        if(rc!=1) return;
    }
    ms_fm1_ready=1;
}
static void drum_delay_drop_track(uint32_t ti);
static void ms_fm1_on(track_t *t,uint32_t note,uint32_t vel)
{
    unsigned i=(unsigned)(t-trk);
    if (i>=MS_TRACKS || i>=trk_live || t->p[P_MUTE] || note>127 || vel>127) return;
    if (!ms_fm1_ready||ms_sample_changing) return;
    uint64_t pitch=(uint64_t)ms_midi_pitch(note)*ms_edit_pitch(song.g[G_TUNE]+midi_fine[i])>>16;
    /* Permit one complex note for audition even if its estimated cost
     * exceeds the current adaptive cap; never bypass it for a chord. */
    uint16_t budget=ms_fm1_pool.cost_budget;
    if(!ms_pool_notes(&ms_fm1_pool)){
        unsigned cost=ms_fm1_pool.part[i].direct_slot<MS_SAMPLE_SLOTS||ms_fm1_pool.part[i].cache?
            MS_FROZEN_COST:ms_plan_cost(&ms_fm1_pool.part[i].plan);
        if(cost>budget&&budget)ms_fm1_pool.cost_budget=(uint16_t)cost;
    }
    ms_pool_note_on(&ms_fm1_pool,i,note,vel,pitch>UINT32_MAX?UINT32_MAX:pitch?(uint32_t)pitch:1u);
    ms_fm1_pool.cost_budget=budget;
}
static void ms_fm1_off(track_t *t,uint32_t note)
{
    if (ms_fm1_ready) ms_pool_note_off(&ms_fm1_pool,(unsigned)(t-trk),note);
}
static void ms_fm1_stop(track_t *t)
{
    unsigned i=(unsigned)(t-trk);
    if(i>=MS_TRACKS)return;
    drum_delay_drop_track(i);
    t->nheld=t->arp_phys=t->arp_note=0;t->arp_ch[0]=t->arp_ch[1]=t->arp_ch[2]=0;
    t->arp_pos=t->arp_off=t->arp_idx=0;
    ms_local_clear_track(&ms_keybed,i);
    if (ms_fm1_ready) ms_pool_stop_track(&ms_fm1_pool,i);
}
static uint32_t ms_fm1_prepare(void)
{
    ms_block_ready=0;
    if(!ms_fm1_ready||ms_sample_changing)return 0;
    if(!pool_current(&ms_fm1_pool)){ms_pool_panic(&ms_fm1_pool);return 0;}
    for(unsigned t=0;t<MS_TRACKS;++t)
        if(t>=trk_live||trk[t].p[P_MUTE])ms_pool_stop_track(&ms_fm1_pool,t);
    return ms_pool_active_mask(&ms_fm1_pool);
}
static int ms_fm1_worker_sane(unsigned n)
{
    for(unsigned t=0;t<MS_TRACKS;++t){
        if(ms_block_counts[1][t]>MS_NOTES)return 0;
        for(unsigned f=0;f<n;++f){
            int32_t v=ms_block_audio[1][t*CTL+f];
            if(v<-(MS_NOTES*32768)||v>MS_NOTES*32768)return 0;
        }
    }
    return 1;
}
static void ms_fm1_join(unsigned n)
{
    for(unsigned t=0;t<MS_TRACKS;++t){
        ms_block_counts[0][t]+=ms_block_counts[1][t];
        for(unsigned f=0;f<n;++f)ms_block_audio[0][t*CTL+f]+=ms_block_audio[1][t*CTL+f];
        ms_block_counts[0][t]+=ms_pool_render_tail(&ms_fm1_pool,t,ms_block_audio[0]+t*CTL,n);
    }
    ms_block_ready=1;
}
static uint32_t ms_fm1_render(track_t *t,int32_t *out,uint32_t n)
{
    unsigned i=(unsigned)(t-trk);
    if (!ms_fm1_ready || ms_sample_changing || i>=MS_TRACKS) {
        for (unsigned j=0;j<n;++j) out[j]=0;
        return 0;
    }
    if(t->p[P_MUTE]) {
        ms_fm1_stop(t);
        for(unsigned j=0;j<n;++j) out[j]=0;
        return 0;
    }
    /* The active project owns the live envelope. Never overwrite a
     * restored PATCH's increments with unrelated legacy UI parameters. */
    if(ms_block_ready){
        for(unsigned j=0;j<n;++j)out[j]=ms_block_audio[0][i*CTL+j];
        return ms_block_counts[0][i];
    }
    return ms_pool_render_track(&ms_fm1_pool,i,out,n);
}
