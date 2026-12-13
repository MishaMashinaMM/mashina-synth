/* SPDX-License-Identifier: GPL-3.0-only
 * Native 22k oscillator experiment. No sampled instruments or RAM cache.
 */
#if FS == 22050
#include "studio_waves.h"
static unsigned studio_table_enabled = 1;

/* The bank is selected once per voice block, including actual pitch
 * modulation. A harmonic must fit below Nyquist, not merely the note.
 * Inc is unsigned Q32 cycles/sample; 2^31 is Nyquist.
 */
static inline unsigned studio_wave_bank(uint32_t inc)
{
    unsigned b = 0;
    uint32_t limit = UINT32_C(0x80000000)/64u;
    while (b < STUDIO_WAVE_BANKS-1 && inc >= limit) {
        ++b;
        limit <<= 1;
    }
    return b;
}
static inline int32_t studio_table_read(const int16_t *table,uint32_t ph)
{
    unsigned i=ph>>24, frac=(ph>>16)&255u;
    int32_t a=table[i], d=(int32_t)table[i+1]-a;
    return a+((d*(int32_t)frac)>>8);
}
static inline int32_t studio_table_osc(unsigned wave, const int16_t *table,
                                      uint32_t ph,uint32_t pw)
{
    switch(wave) {
    case 0: return studio_table_read(table,ph);
    case 1: pw=UINT32_C(0x80000000); /* square */
            /* fall through */
    case 4: return (studio_table_read(table,ph)-
                     studio_table_read(table,ph+pw))/2;
    case 2: return osc_tri(ph); /* unchanged cheap triangle */
    default: return osc_sine(ph);
    }
}
#endif
