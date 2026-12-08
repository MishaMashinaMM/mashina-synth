/* SPDX-License-Identifier: GPL-3.0-only */
/* Compile-only integration harness, not a release firmware. Included after
 * core.h and engines.c in a disposable inherited checkout. */
#include "../../synth/pcm.c"
#define mul ms_engine_private_mul
#define combine ms_engine_private_combine
#include "../../synth/engine.c"
#undef combine
#undef mul
#include "../../synth/pool.c"

/* Original generated test waves, no proprietary samples. Approx. C4 at FS. */
static const int16_t ms_demo_a[168]={0,897,1794,2687,3577,4462,5341,6212,7074,7927,8768,9597,10413,11214,12000,12769,13520,14252,14964,15655,16324,16971,17593,18191,18764,19310,19830,20321,20785,21219,21623,21997,22341,22653,22934,23182,23398,23582,23732,23849,23933,23983,24000,23983,23933,23849,23732,23582,23398,23182,22934,22653,22341,21997,21623,21219,20785,20321,19830,19310,18764,18191,17593,16971,16324,15655,14964,14252,13520,12769,12000,11214,10413,9597,8768,7927,7074,6212,5341,4462,3577,2687,1794,897,0,-897,-1794,-2687,-3577,-4462,-5341,-6212,-7074,-7927,-8768,-9597,-10413,-11214,-12000,-12769,-13520,-14252,-14964,-15655,-16324,-16971,-17593,-18191,-18764,-19310,-19830,-20321,-20785,-21219,-21623,-21997,-22341,-22653,-22934,-23182,-23398,-23582,-23732,-23849,-23933,-23983,-24000,-23983,-23933,-23849,-23732,-23582,-23398,-23182,-22934,-22653,-22341,-21997,-21623,-21219,-20785,-20321,-19830,-19310,-18764,-18191,-17593,-16971,-16324,-15655,-14964,-14252,-13520,-12769,-12000,-11214,-10413,-9597,-8768,-7927,-7074,-6212,-5341,-4462,-3577,-2687,-1794,-897};
static const int16_t ms_demo_b[168]={0,1383,2757,4117,5455,6763,8034,9262,10441,11566,12629,13628,14558,15415,16196,16899,17523,18066,18528,18910,19211,19435,19583,19657,19661,19598,19473,19289,19053,18767,18439,18072,17673,17247,16799,16333,15857,15373,14887,14403,13925,13456,13000,12559,12136,11733,11350,10989,10650,10333,10039,9765,9511,9276,9057,8853,8660,8478,8302,8131,7961,7791,7616,7435,7245,7044,6829,6599,6353,6088,5804,5500,5176,4832,4467,4084,3682,3262,2828,2379,1918,1447,969,486,0,-486,-969,-1447,-1918,-2379,-2828,-3262,-3682,-4084,-4467,-4832,-5176,-5500,-5804,-6088,-6353,-6599,-6829,-7044,-7245,-7435,-7616,-7791,-7961,-8131,-8302,-8478,-8660,-8853,-9057,-9276,-9511,-9765,-10039,-10333,-10650,-10989,-11350,-11733,-12136,-12559,-13000,-13456,-13925,-14403,-14887,-15373,-15857,-16333,-16799,-17247,-17673,-18072,-18439,-18767,-19053,-19289,-19473,-19598,-19661,-19657,-19583,-19435,-19211,-18910,-18528,-18066,-17523,-16899,-16196,-15415,-14558,-13628,-12629,-11566,-10441,-9262,-8034,-6763,-5455,-4117,-2757,-1383};
static ms_bank ms_demo_bank;
static ms_pool ms_fm1_pool;
static uint8_t ms_fm1_ready;
static void ms_fm1_init(void)
{
    if (ms_fm1_ready) return;
    ms_pool_init(&ms_fm1_pool,16,16);
    ms_demo_bank.generation=1;
    ms_demo_bank.slot[0]=(ms_pcm_sample){ms_demo_a,168,0,168};
    ms_demo_bank.slot[1]=(ms_pcm_sample){ms_demo_b,168,0,168};
    ms_pool_bank(&ms_fm1_pool,&ms_demo_bank);
    for (unsigned i=0;i<MS_TRACKS;++i) {
        ms_recipe r={0};
        r.osc[0]=(ms_osc_recipe){1,0,16384,65536};
        r.osc[1]=(ms_osc_recipe){1,1,16384,65536};
        ms_pool_patch(&ms_fm1_pool,i,&r,0);
    }
    ms_fm1_ready=1;
}
static void ms_fm1_on(track_t *t,uint32_t note,uint32_t vel)
{
    unsigned i=(unsigned)(t-trk);
    if (i>=MS_TRACKS || i>=trk_live || t->p[P_MUTE] || note>127 || vel>127) return;
    ms_fm1_init();
    ms_pool_note_on(&ms_fm1_pool,i,note,vel,ms_midi_pitch(note));
}
static void ms_fm1_off(track_t *t,uint32_t note)
{
    if (ms_fm1_ready) ms_pool_note_off(&ms_fm1_pool,(unsigned)(t-trk),note);
}
static void ms_fm1_stop(track_t *t)
{
    if (ms_fm1_ready) ms_pool_stop_track(&ms_fm1_pool,(unsigned)(t-trk));
}
static uint32_t ms_fm1_render(track_t *t,int32_t *out,uint32_t n)
{
    unsigned i=(unsigned)(t-trk);
    if (!ms_fm1_ready || i>=MS_TRACKS) {
        for (unsigned j=0;j<n;++j) out[j]=0;
        return 0;
    }
    ms_part *p=&ms_fm1_pool.part[i];
    /* Temporary mapping to the inherited envelope controls; old mixer
     * already applies track level and pan, so do not apply them twice. */
    unsigned a=(unsigned)t->p[P_ATK]&127u, r=(unsigned)t->p[P_REL]&127u;
    p->live.attack=(uint16_t)(32768u/(1u+a*64u));
    p->live.release=(uint16_t)(32768u/(1u+r*128u));
    return ms_pool_render_track(&ms_fm1_pool,i,out,n);
}
