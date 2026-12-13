/* SPDX-License-Identifier: GPL-3.0-only
 * STUDIO filter cost experiments. The reference is the inherited T-SVF.
 * All mutable cache/filter state belongs to the voice, not either core.
 */
#if FS == 22050
static unsigned studio_filter_mode; /* 0 reference, 1 exact cache, 2 cheap nonresonant LP */
static void studio_filter_coeff(voice_t *v, tsvf_t *c, int32_t cut, int32_t res)
{
    cut=clamp(cut,0,127*256);
    res=clamp(res,0,127);
    /* Zero is invalid (note-on clears it). s[3..6] are free in ANALOG. */
    int32_t key=1+cut*128+res;
    if(v->s[3]==key){
        c->a1=v->s[4];c->a2=v->s[5];c->a3=v->s[6];
    }else{
        tsvf_coef(c,cut,res);
        v->s[3]=key;v->s[4]=c->a1;v->s[5]=c->a2;v->s[6]=c->a3;
    }
}
static inline int32_t studio_lp_alpha(int32_t cut)
{
    cut=clamp(cut,0,127*256);
    unsigned i=(unsigned)cut>>8;
    int32_t a=studio_lp_q15[i];
    if(i<127u) a+=((studio_lp_q15[i+1]-a)*(cut&255))>>8;
    return a;
}
/* Two cascaded one-poles, alpha selected for combined -3 dB at cutoff.
 * Deliberately different from the T-SVF; only zero-resonance patches.
 * States and input are bounded, hence Q15 products fit in signed 32 bits.
 */
static inline int32_t studio_lp2(int32_t in,int32_t a,int32_t *s1,int32_t *s2)
{
    in=clamp(in,-32768,32767);
    *s1+=mulq15(in-*s1,a);
    *s2+=mulq15(*s1-*s2,a);
    return *s2;
}
#endif
