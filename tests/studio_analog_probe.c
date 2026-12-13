/* SPDX-License-Identifier: GPL-3.0-only */
#define main inherited_hostsim_main
#include "hostsim.c"
#undef main
#include <assert.h>
#include "../studio/output_rate.inc"

#if FS == 22050
static void filter_test(void)
{
    voice_t v={0};
    for(int cut=-256;cut<=128*256;cut+=137){
        for(int res=0;res<=127;res+=7){
            tsvf_t a,b,c;
            tsvf_coef(&a,cut,res);
            studio_filter_coeff(&v,&b,cut,res);
            studio_filter_coeff(&v,&c,cut,res);
            assert(a.a1==b.a1 && a.a2==b.a2 && a.a3==b.a3);
            assert(a.a1==c.a1 && a.a2==c.a2 && a.a3==c.a3);
        }
    }
    for(int cut=0;cut<=127*256;cut+=256){
        int32_t s1=0,s2=0,a=studio_lp_alpha(cut);
        assert(a>0 && a<32768);
        for(int i=0;i<22050;++i){
            int32_t x=studio_lp2(i<11025?16000:-16000,a,&s1,&s2);
            assert(x>=-32768 && x<=32767);
        }
        assert(s2 < -15800 && s2 >= -16200);
    }
    for(unsigned i=1;i<128;++i) assert(studio_lp_q15[i]>=studio_lp_q15[i-1]);
}
static void oscillator_table_test(void)
{
    assert(sizeof studio_saw_table == 3598u);
    for(unsigned b=0;b<STUDIO_WAVE_BANKS;++b) {
        uint32_t limit=(UINT32_C(0x80000000)/64u)<<b;
        assert(studio_wave_bank(limit-1)==b);
        if(b+1<STUDIO_WAVE_BANKS) assert(studio_wave_bank(limit)==b+1);
        assert(studio_saw_table[b][0]==studio_saw_table[b][256]);
        int64_t dc=0; uint64_t energy=0;
        for(unsigned i=0;i<256;++i){
            int32_t x=studio_table_read(studio_saw_table[b],i<<24);
            assert(x==studio_saw_table[b][i]);
            dc+=x; energy+=(uint64_t)((int64_t)x*x);
            assert(studio_table_osc(1,studio_saw_table[b],i<<24,0)==
                   studio_table_osc(4,studio_saw_table[b],i<<24,0x80000000u));
        }
        assert(dc==0 && energy>0);
        /* Quantized table must have negligible energy above its harmonic limit. */
        unsigned h=64u>>b;
        for(unsigned k=h+1;k<=128;++k){
            double re=0,im=0;
            for(unsigned i=0;i<256;++i){
                double a=6.283185307179586*(double)(k*i)/256.0;
                re+=studio_saw_table[b][i]*cos(a);
                im+=studio_saw_table[b][i]*sin(a);
            }
            assert(sqrt(re*re+im*im)/256.0<1.0);
        }
    }
}
#endif

static void output_rate_test(void)
{
    studio_output_state st={{0,0}};
    const int32_t a[]={100,-100,300,-300}, b[]={500,-500};
    int32_t out[8];
    studio_expand(&st,a,out,2);
#if FS == 22050
    assert(out[0]==50 && out[1]==-50 && out[2]==100 && out[3]==-100);
    assert(out[4]==200 && out[5]==-200 && out[6]==300 && out[7]==-300);
    studio_expand(&st,b,out,1);
    assert(out[0]==400 && out[1]==-400 && out[2]==500 && out[3]==-500);
    assert(pitch_inc(2047)>0x80000000u);
#else
    assert(!memcmp(a,out,sizeof a));
    studio_expand(&st,b,out,1);
    assert(!memcmp(b,out,sizeof b));
#endif
    /* Both clock domains must yield the same musical pitch. */
    const double hz=(double)pitch_inc(69*16)*FS/4294967296.0;
    assert(fabs(hz-440.0)<0.01);
    assert(fabs((double)pitch_inc(81*16)*FS/4294967296.0-880.0)<0.01);
}


/* No drum renderer yet: track 6 is deliberately melodic to measure DSP.
 * All notes held; no silent voices may pass the sustained-energy gate. */
static const unsigned counts[2][6] = {
    {4,4,4,4,4,4}, {6,6,5,5,5,5}
};
static const unsigned waves[6] = {0,1,0,2,3,4};
static const unsigned mix[6] = {0,0,58,0,48,0};
static const unsigned cutoff[6] = {72,90,60,85,127,100};
static const unsigned res[6] = {48,25,18,35,0,12};

int main(int argc, char **argv)
{
    assert(argc == 3 || argc == 4);
    unsigned lowres=argc==4 && !strcmp(argv[3],"lowres");
    unsigned serial=argc==4 && !strcmp(argv[3],"serial");
    assert(argc==3 || lowres || serial);
    unsigned target = (unsigned)atoi(argv[2]);
    assert(target == 24 || target == 32);
    unsigned profile = target == 32;
    assert(!strcmp(argv[1],"reference") || !strcmp(argv[1],"lean") ||
           !strcmp(argv[1],"table") || !strcmp(argv[1],"cache") ||
           !strcmp(argv[1],"fastfilter"));
    studio_lean_enabled = strcmp(argv[1],"reference")!=0;
#if FS == 22050
    studio_table_enabled = !strcmp(argv[1],"table");
    studio_filter_mode = !strcmp(argv[1],"fastfilter")?2:!strcmp(argv[1],"cache")?1:0;
    oscillator_table_test();
    filter_test();
#else
    assert(strcmp(argv[1],"table")!=0 && strcmp(argv[1],"cache")!=0 &&
           strcmp(argv[1],"fastfilter")!=0);
#endif
    assert(FS != 22050 || studio_lean_enabled);
    output_rate_test();
    host_tracks_init();
    mc_host = !serial; /* simulate dispatch, or run all tracks on core 0 */
    mc_host_v12 = serial; /* retain identical admission ceiling in comparison */
    gov_cap = 32; /* admission fixture, not hardware capacity */
    assert(voice_cap() == 32);
    for (unsigned t = 0; t < NTRK; ++t) {
        track_t *p = &trk[t];
        host_preset(p, 0, 0);
        p->p[P_VOICE] = V_POLY;
        p->p[P_AMODE] = 0;
        p->p[P_MORPH] = 0;
        p->p[P_FTYPE] = 0;
        p->p[P_ATK] = 0;
        p->p[P_DEC] = 0;
        p->p[P_SUS] = 127;
        p->p[P_REL] = 0;
        p->p[P_ED_FLT] = t == 0 ? 25 : 0;
        p->p[P_E0] = waves[t];
        p->p[P_E1] = mix[t] ? 8 : 0;
        p->p[P_E2] = mix[t];
        p->p[P_E3] = t == 3 ? 8 : 0;
        p->p[P_E4] = cutoff[t];
        p->p[P_E5] = lowres && (t==2 || t==3 || t==5) ? 0 : res[t];
        p->p[P_E6] = 0;
        p->p[P_E7] = 0;
        for (unsigned f = 0; f < 4; ++f) p->p[P_DIST+f] = 0;
        for (unsigned j = 0; j < counts[profile][t]; ++j)
            trk_note_on(p, 36 + 5*t + 3*j, 90);
    }
    assert(busy_now() == target);
    const unsigned kills = voice_kills;
    int32_t out[2*STUDIO_OUTPUT_FRAMES];
    studio_output_state output={{0,0}};
    uint64_t energy = 0, ns = 0, digest=UINT64_C(14695981039346656037);
    const unsigned blocks = FS / CTL;
    for (unsigned k = 0; k < 2*blocks; ++k) {
        uint64_t start = now_ns();
        studio_output_block(&output,out);
        if (k >= blocks) {
            ns += now_ns()-start;
            for (unsigned j=0;j<2*STUDIO_OUTPUT_FRAMES;++j) {
                energy += (uint64_t)(out[j] < 0 ? -(int64_t)out[j] : out[j]);
                digest=(digest^(uint32_t)out[j])*UINT64_C(1099511628211);
            }
            assert(busy_now() == target);
        }
    }
    assert(energy > 0 && voice_kills == kills);
    for (unsigned t = 0; t < NTRK; ++t)
        for (unsigned j = 0; j < counts[profile][t]; ++j)
            trk_note_off(&trk[t], 36 + 5*t + 3*j);
    for (unsigned k = 0; k < 2*blocks; ++k) studio_output_block(&output,out);
    assert(busy_now() == 0);
    printf("%s %u Hz %s: %u sustained voices, no steals, releases cleared; host ns/output-frame %.2f, energy %llu, digest %016llx\n",
        argv[1], (unsigned)FS, lowres?"lowres":serial?"serial":"mixed", target, (double)ns/(blocks*STUDIO_OUTPUT_FRAMES), (unsigned long long)energy,(unsigned long long)digest);
    return 0;
}
