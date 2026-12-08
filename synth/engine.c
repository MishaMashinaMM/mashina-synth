/* SPDX-License-Identifier: GPL-3.0-only */
#include "engine.h"

static uint16_t clamp_q15(uint16_t x) { return x > MS_PCM_ONE ? MS_PCM_ONE : x; }
static int32_t mul(int32_t a, int32_t b) { return a*b / MS_PCM_ONE; }

int ms_plan_compile(ms_plan *p, const ms_bank *b, const ms_recipe *r)
{
    if (!p) return 0;
    *p = (ms_plan){0};
    if (!b || !r || r->interaction > MS_RING) return 0;
    uint32_t gains = 0;
    for (unsigned i=0; i<MS_PCM_OSCS; ++i) {
        const ms_osc_recipe *o = &r->osc[i];
        if (!o->enabled) continue;
        if (o->slot >= MS_PCM_SLOTS || !ms_pcm_valid(&b->slot[o->slot]) ||
            !o->rate_q16 || o->gain > MS_PCM_ONE) return 0;
        gains += o->gain;
        p->index[p->count++] = (uint8_t)i;
    }
    if (!p->count || (r->interaction==MS_ADD && gains>MS_PCM_ONE) ||
        (r->interaction==MS_RING && p->count!=2)) return 0;
    p->bank=b; p->generation=b->generation; p->recipe=*r;
    return 1;
}
int ms_plan_current(const ms_plan *p)
{
    return p && p->bank && p->count && p->bank->generation==p->generation;
}
static int same_recipe(const ms_recipe *a, const ms_recipe *b)
{
    if (a->interaction!=b->interaction) return 0;
    for (unsigned i=0;i<MS_PCM_OSCS;++i) {
        const ms_osc_recipe *x=&a->osc[i], *y=&b->osc[i];
        if (!!x->enabled != !!y->enabled) return 0;
        if (x->enabled && (x->slot!=y->slot || x->gain!=y->gain ||
                           x->rate_q16!=y->rate_q16)) return 0;
    }
    return 1;
}
int ms_cache_matches(const ms_cache *c,const ms_plan *p)
{
    return c && c->valid && ms_plan_current(p) && c->bank==p->bank &&
           c->generation==p->generation && same_recipe(&c->recipe,&p->recipe);
}
static int32_t combine(const int32_t *x, unsigned n, unsigned mode)
{
    if (mode==MS_RING) return mul(x[0],x[1]);
    int32_t y=0;
    for (unsigned i=0;i<n;++i) y+=x[i];
    return y;
}
int ms_freeze_root(ms_cache *c,const ms_plan *p,int16_t *dst,size_t cap)
{
    if (!c) return 0;
    *c=(ms_cache){0};
    if (!dst || !ms_plan_current(p)) return 0;
    const ms_pcm_sample *s[MS_PCM_OSCS];
    uint16_t g[MS_PCM_OSCS];
    for (unsigned i=0;i<p->count;++i) {
        const ms_osc_recipe *o=&p->recipe.osc[p->index[i]];
        s[i]=&p->bank->slot[o->slot]; g[i]=o->gain;
        if (o->rate_q16!=65536 || s[i]->frames!=s[0]->frames ||
            s[i]->loop_start!=s[0]->loop_start || s[i]->loop_end!=s[0]->loop_end) return 0;
    }
    if (cap<s[0]->frames) return 0;
    for (uint32_t f=0;f<s[0]->frames;++f) {
        int32_t x[MS_PCM_OSCS];
        for (unsigned i=0;i<p->count;++i) x[i]=mul(ms_pcm_at(s[i],f),g[i]);
        int32_t y=combine(x,p->count,p->recipe.interaction);
        if (y>32767) y=32767; /* ring(-32768,-32768) */
        dst[f]=(int16_t)y;
    }
    c->bank=p->bank; c->generation=p->generation; c->recipe=p->recipe;
    c->sample=*s[0]; c->sample.data=dst; c->valid=1;
    return 1;
}
int ms_voice_start(ms_voice *v,const ms_plan *p,uint32_t pitch,uint16_t velocity)
{
    if (!v) return 0;
    *v=(ms_voice){0};
    if (!pitch || !ms_plan_current(p)) return 0;
    for (unsigned i=0;i<p->count;++i) {
        const ms_osc_recipe *o=&p->recipe.osc[p->index[i]];
        uint64_t step=(uint64_t)pitch*o->rate_q16 / 65536;
        if (!step || step>UINT32_MAX ||
            !ms_pcm_start(&v->osc[i],&p->bank->slot[o->slot],(uint32_t)step)) return 0;
        v->gain[i]=o->gain;
    }
    v->count=p->count; v->interaction=p->recipe.interaction;
    v->velocity=clamp_q15(velocity); v->active=1;
    return 1;
}
int ms_voice_start_frozen(ms_voice *v,const ms_plan *p,const ms_cache *c,uint32_t pitch,uint16_t velocity)
{
    if (!v) return 0;
    *v=(ms_voice){0};
    if (!ms_cache_matches(c,p) || !ms_pcm_start(&v->osc[0],&c->sample,pitch)) return 0;
    v->count=1; v->gain[0]=MS_PCM_ONE;
    v->velocity=clamp_q15(velocity); v->active=1;
    return 1;
}
void ms_voice_release(ms_voice *v) { if (v) v->released=1; }
int32_t ms_voice_next(ms_voice *v,const ms_live *l)
{
    if (!v || !v->active || !l) return 0;
    int32_t x[MS_PCM_OSCS];
    unsigned sounding=0;
    for (unsigned i=0;i<v->count;++i) {
        sounding+=v->osc[i].active!=0;
        x[i]=mul(ms_pcm_next(&v->osc[i]),v->gain[i]);
    }
    if (!sounding) { v->active=0; return 0; }
    int32_t y=combine(x,v->count,v->interaction);
    if (y>32767) y=32767;
    if (v->released) {
        uint16_t step=clamp_q15(l->release);
        if (!step || step>=v->env) { v->active=0; return 0; }
        v->env-=step;
    } else {
        uint32_t env=(uint32_t)v->env+clamp_q15(l->attack);
        v->env=(uint16_t)(env>MS_PCM_ONE?MS_PCM_ONE:env);
    }
    v->filter+=mul(y-v->filter,clamp_q15(l->cutoff));
    return mul(mul(mul(v->filter,v->env),v->velocity),clamp_q15(l->level));
}
