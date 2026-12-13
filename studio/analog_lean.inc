/* SPDX-License-Identifier: GPL-3.0-only
 * Derived from firmware/src/eng_analog.c (Leo Kuroshita, Hügelton
 * Instruments, Juan Ignacio Antonucci). Included after analog_render
 * by the STUDIO-only disposable host probe. Not a hardware build.
 */
#include "wave_table.inc"
#include "filter_lean.inc"
static unsigned studio_lean_enabled = 1;
static void studio_analog_render(track_t *t, voice_t *v, int32_t *out,
                                 uint32_t n, const vmod_t *m)
{
    const int16_t *p = t->p;
    uint32_t wave = (uint32_t)p[P_E0];
    if (wave > 4u) wave = 0u;
    const int32_t m2 = p[P_E2] * 258, m1 = 32767 - m2;
    const int32_t nz = p[P_E3] * 200;
    const uint32_t inc1 = m->inc;
    const uint32_t inc2 = m2 && (p[P_E1] || p[P_E7])
        ? fine_pitch_inc(cents_inc(m->pitch16 + p[P_E7] * 16,
                                  p[P_E1], 0), m->fine) : inc1;
    /* Never fold an above-Nyquist fundamental into an incorrect pitch.
     * Keep its phase/time state advancing; silence only that oscillator. */
    const unsigned audible1 = FS != 22050 || inc1 < 0x80000000u;
    const unsigned audible2 = FS != 22050 || inc2 < 0x80000000u;
    const uint32_t pw = wave == 4u ? an_pw(t, m) : 0;
#if FS == 22050
    const unsigned table_on = studio_table_enabled && (wave < 2u || wave == 4u);
    const int16_t *tab1 = table_on ? studio_saw_table[studio_wave_bank(inc1)] : 0;
    const int16_t *tab2 = table_on && m2 ? studio_saw_table[studio_wave_bank(inc2)] : 0;
#endif
    uint32_t ph0 = v->ph[0], ph1 = v->ph[1];
    int32_t ic1 = v->s[0], ic2 = v->s[1], nst = v->s[2];
    /* Experimental open-filter fast path: not bit-identical to a
     * maximally open low-pass. Only when no filter EG/mod is requested.
     * Patches in this probe are immutable while sounding. */
    const unsigned open = p[P_E4] == 127 && p[P_E5] == 0 &&
                          p[P_ED_FLT] == 0 && m->cutoff == 0;
    tsvf_t flt;
#if FS == 22050
    unsigned cheap=studio_filter_mode==2 && p[P_E5]==0 && !open;
    int32_t alpha=0;
    /* Reset states on algorithm transitions (e.g. changing RES).
     * Runtime mode switching is not exposed by the probe. */
    if ((unsigned)v->s[7]!=cheap) {ic1=ic2=0;v->s[7]=(int32_t)cheap;}
#endif
    if (!open) {
        int32_t cut = p[P_E4] * 256 + m->cutoff +
                      (v->pitch16 - 60 * 16) * 4;
#if FS == 22050
        if(cheap) alpha=studio_lp_alpha(cut);
        else if(studio_filter_mode) studio_filter_coeff(v,&flt,cut,p[P_E5]);
        else
#endif
            tsvf_coef(&flt, cut, p[P_E5]);
    }
    /* No waveform morph, extended oscillator family, or per-voice drive.
     * The inherited track mixer still owns the track distortion send. */
    for (uint32_t i = 0; i < n; ++i) {
        int32_t a = !audible1 ? 0 :
#if FS == 22050
                    tab1 ? studio_table_osc(wave,tab1,ph0,pw) :
#endif
                    wave == 4u ? osc_pulse(ph0, inc1, pw) : an_osc(wave, ph0, inc1);
        int32_t s = a;
        if (m2) {
            int32_t b = !audible2 ? 0 :
#if FS == 22050
                        tab2 ? studio_table_osc(wave,tab2,ph1,pw) :
#endif
                        wave == 4u ? osc_pulse(ph1, inc2, pw) : an_osc(wave, ph1, inc2);
            s = mulq15(a, m1) + mulq15(b, m2);
            ph1 += inc2;
        }
        ph0 += inc1;
        if (nz) s += mulq15((int32_t)(noise32(&nst) >> 17) - 16384, nz);
        if (!open) {
            int32_t y =
#if FS == 22050
                cheap ? studio_lp2(s >> 1,alpha,&ic1,&ic2) :
#endif
                tsvf_lp(&flt, s >> 1, &ic1, &ic2);
            s = soft_knee(y, 16000) * 2;
        } else {
            s = clamp(s, -32768, 32767);
        }
        out[i] += voice_amp(s, m, i) * 2;
    }
    v->ph[0] = ph0;
    v->ph[1] = ph1;
    v->s[0] = open ? 0 : ic1;
    v->s[1] = open ? 0 : ic2;
    v->s[2] = nst;
}
