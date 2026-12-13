/* SPDX-License-Identifier: GPL-3.0-only */
#define main inherited_hostsim_main
#include "hostsim.c"
#undef main
#include <assert.h>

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
    assert(argc == 3);
    unsigned target = (unsigned)atoi(argv[2]);
    assert(target == 24 || target == 32);
    unsigned profile = target == 32;
    assert(!strcmp(argv[1],"reference") || !strcmp(argv[1],"lean"));
    studio_lean_enabled = !strcmp(argv[1],"lean");
    host_tracks_init();
    mc_host = 1; /* serial simulation of the inherited second-core jobs */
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
        p->p[P_E5] = res[t];
        p->p[P_E6] = 0;
        p->p[P_E7] = 0;
        for (unsigned f = 0; f < 4; ++f) p->p[P_DIST+f] = 0;
        for (unsigned j = 0; j < counts[profile][t]; ++j)
            trk_note_on(p, 36 + 5*t + 3*j, 90);
    }
    assert(busy_now() == target);
    const unsigned kills = voice_kills;
    int32_t out[2*CTL];
    uint64_t energy = 0, ns = 0;
    const unsigned blocks = FS / CTL;
    for (unsigned k = 0; k < 2*blocks; ++k) {
        uint64_t start = now_ns();
        mix_block(out, CTL);
        if (k >= blocks) {
            ns += now_ns()-start;
            for (unsigned j=0;j<2*CTL;++j)
                energy += (uint64_t)(out[j] < 0 ? -(int64_t)out[j] : out[j]);
            assert(busy_now() == target);
        }
    }
    assert(energy > 0 && voice_kills == kills);
    for (unsigned t = 0; t < NTRK; ++t)
        for (unsigned j = 0; j < counts[profile][t]; ++j)
            trk_note_off(&trk[t], 36 + 5*t + 3*j);
    for (unsigned k = 0; k < 2*blocks; ++k) mix_block(out, CTL);
    assert(busy_now() == 0);
    printf("%s: %u sustained voices, no steals, releases cleared; host ns/frame %.2f, energy %llu\n",
        argv[1], target, (double)ns/(blocks*CTL), (unsigned long long)energy);
    return 0;
}
