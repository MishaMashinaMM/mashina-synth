/* SPDX-License-Identifier: GPL-3.0-only */
#include "engine.h"

static uint16_t clamp_q15(uint16_t x) { return x > MS_PCM_ONE ? MS_PCM_ONE : x; }
static int32_t mul(int32_t a, int32_t b) { return a*b / MS_PCM_ONE; }

int ms_plan_compile(ms_plan *p, const ms_bank *b, const ms_recipe *r)
{
    if (!p) return 0;
    *p = (ms_plan){0};
    if (!b || !r || r->interaction > MS_PAIRS || r->routes>MS_ROUTES || r->fold>32768) return 0;
    if(r->filter.mode>MS_FILTER_NOTCH||r->filter.cutoff>32768||
       r->filter.resonance>32768||r->filter.drive>32768) return 0;
    if(r->interaction==MS_PAIRS) {
        for(unsigned i=0;i<MS_PAIRS_COUNT;++i)
            if(r->pair[i].mode>MS_PAIR_XFADE||r->pair[i].amount>32768||r->pair[i].level>32768) return 0;
    }
    for(unsigned i=0;i<r->routes;++i) {
        const ms_route *m=&r->route[i];
        if(m->source==MS_ROUTE_OFF)continue;
        if(m->source>=MS_SOURCES || m->target>MS_MOD_PAIR_LEVEL ||
           ((m->target==MS_MOD_GAIN||m->target==MS_MOD_RATE||m->target==MS_MOD_SCAN||m->target==MS_MOD_PHASE) &&
            m->osc>=MS_PCM_OSCS)) return 0;
        if((m->target==MS_MOD_GAIN||m->target==MS_MOD_RATE||m->target==MS_MOD_SCAN||m->target==MS_MOD_PHASE)&&!r->osc[m->osc].enabled)continue;
        /* A temporarily unavailable modulation destination is suspended,
         * not deleted. Still reject malformed pair indices. */
        if(m->target>=MS_MOD_CUTOFF && m->target<=MS_MOD_DRIVE && r->filter.mode==MS_FILTER_OFF) continue;
        if(m->target>=MS_MOD_PAIR_AMOUNT) {
            if(m->osc>=MS_PAIRS_COUNT)return 0;
            if(r->interaction!=MS_PAIRS)continue;
        }
        if(m->target==MS_MOD_PHASE && r->wave[m->osc].mode!=MS_MODE_TABLE) continue;
        if(m->target==MS_MOD_SCAN && r->wave[m->osc].mode==MS_MODE_PCM) continue;
        if(m->source<MS_LFOS) {
            if(r->lfo[m->source].shape>MS_SQUARE) return 0;
            if(m->amount) p->lfo_mask|=(uint8_t)(1u<<m->source);
        } else if(m->source<MS_SOURCE_ENV) {
            unsigned k=m->source-MS_SOURCE_OSC;
            if(!r->osc[k].enabled) continue;
            if(m->amount) p->audio_mask|=(uint8_t)(1u<<k);
        } else {
            unsigned k=m->source-MS_SOURCE_ENV;
            if(m->amount) p->env_mask|=(uint8_t)(1u<<k);
        }
        if(m->amount)p->route_mask|=(uint16_t)(1u<<i);
    }
    for(unsigned k=0;k<MS_ENVS;++k) {
        const ms_mod_env *e=&r->env[k];
        if(e->attack>MS_ENV_MAX_FRAMES||e->hold>MS_ENV_MAX_FRAMES||
           e->decay>MS_ENV_MAX_FRAMES||e->end>32768) return 0;
        if(p->env_mask&(1u<<k)) {
            if(e->attack) p->envelope[k].attack_step=UINT32_C(0x80000000)/e->attack;
            if(e->decay) p->envelope[k].decay_step=((32768u-e->end)<<16)/e->decay;
        }
    }
    uint32_t gains = 0; unsigned enabled=0;
    for (unsigned i=0; i<MS_PCM_OSCS; ++i) {
        const ms_osc_recipe *o = &r->osc[i];
        if (!o->enabled) continue;
        ++enabled; gains+=o->gain;
        if (o->slot >= MS_SAMPLE_SLOTS || !o->rate_q16 || o->gain > MS_PCM_ONE) return 0;
        const ms_wave *w=&r->wave[i];
        const ms_pcm_sample *s=&b->slot[o->slot];
        if(!ms_rate_valid(b->sample_rate[o->slot])) return 0;
        const ms_pcm_edit *e=&r->pcm[i];
        unsigned empty=!s->data&&!s->frames&&!s->loop_start&&!s->loop_end;
        if(!empty&&!ms_pcm_valid(s)) return 0;
        if(w->mode>MS_MODE_GRAIN) return 0;
        if(w->mode==MS_MODE_PCM) {
            uint32_t end=e->end?e->end:32768u;
            if(e->start>=end||end>32768u||e->loop>MS_PCM_REGION_LOOP||e->reverse>1) return 0;
            if(!empty&&(e->start||e->end||e->loop||e->reverse)) {
                uint32_t lo=(uint32_t)(((uint64_t)s->frames*e->start)>>15);
                uint32_t hi=(uint32_t)(((uint64_t)s->frames*end+32767u)>>15);
                ms_pcm_sample *d=&p->region[i];
                d->data=(const uint8_t *)s->data+(size_t)lo*ms_pcm_stride(s);d->pcm8=s->pcm8;
                d->frames=hi-lo;
                if(e->loop==MS_PCM_REGION_LOOP) d->loop_end=d->frames;
                else if(e->loop==MS_PCM_BANK_LOOP&&s->loop_end) {
                    uint32_t a=s->loop_start>lo?s->loop_start:lo;
                    uint32_t bnd=s->loop_end<hi?s->loop_end:hi;
                    if(a<bnd) {d->loop_start=a-lo;d->loop_end=bnd-lo;}
                }
                p->pcm_edit_mask|=(uint8_t)(1u<<i);
            }
        }
        if(w->mode==MS_MODE_TABLE) {
            if(w->log2_size<4 || w->log2_size>11 || !w->cycles || w->cycles>256 ||
               w->scan>32768) return 0;
            if(!empty&&(w->first>s->frames||
               ((uint32_t)w->cycles<<w->log2_size)>s->frames-w->first)) {
                p->mismatch_mask|=(uint8_t)(1u<<i);continue;
            }
            if(!empty) p->wave_mask|=(uint8_t)(1u<<i);
        } else if(w->mode==MS_MODE_GRAIN) {
            const ms_grain *g=&r->grain[i];
            if(g->log2_size<6||g->log2_size>12||g->position>32768||g->spread>32768||
               g->density>32768||g->pitch_jitter>16384||g->reverse>32768||g->window>MS_GRAIN_SOFT) return 0;
            if(!empty) p->grain_mask|=(uint8_t)(1u<<i);
        }
        if(empty) {p->missing_mask|=(uint8_t)(1u<<i);continue;}
        p->index[p->count++] = (uint8_t)i;
        p->osc_mask|=(uint8_t)(1u<<i);
    }
    /* A silent PATCH is editable; additions saturate before the filter. */
    (void)gains;
    if(r->interaction==MS_RING && enabled>2) return 0;
    /* Preserve route definitions, but suspend connections to/from missing
     * or incompatible oscillators. Recalculate execution masks. */
    p->lfo_mask=p->audio_mask=p->env_mask=0;
    for(unsigned i=0;i<r->routes;++i)if(p->route_mask&(1u<<i)){
        const ms_route *m=&r->route[i];unsigned src=m->source,dst=m->target;
        if((src>=MS_SOURCE_OSC&&src<MS_SOURCE_ENV&&!(p->osc_mask&(1u<<(src-MS_SOURCE_OSC))))||
           ((dst==MS_MOD_GAIN||dst==MS_MOD_RATE||dst==MS_MOD_SCAN||dst==MS_MOD_PHASE)&&!(p->osc_mask&(1u<<m->osc)))||
           (dst>=MS_MOD_PAIR_AMOUNT&&!(p->osc_mask&(3u<<(2u*m->osc))))) {
            p->route_mask&=(uint16_t)~(1u<<i);continue;
        }
        if(src<MS_LFOS)p->lfo_mask|=(uint8_t)(1u<<src);
        else if(src<MS_SOURCE_ENV)p->audio_mask|=(uint8_t)(1u<<(src-MS_SOURCE_OSC));
        else p->env_mask|=(uint8_t)(1u<<(src-MS_SOURCE_ENV));
    }
    for(unsigned i=0;i<r->routes;++i)if(p->route_mask&(1u<<i))
        p->route_index[p->route_count++]=(uint8_t)i;
    p->bank=b; p->generation=b->generation; p->recipe=*r;
    return 1;
}
unsigned ms_recipe_uses_slot(const ms_recipe *r,unsigned slot)
{
    if(!r||slot>=MS_SAMPLE_SLOTS) return 0;
    for(unsigned i=0;i<MS_PCM_OSCS;++i)
        if(r->osc[i].enabled&&r->osc[i].slot==slot) return 1;
    return 0;
}
int ms_plan_current(const ms_plan *p)
{
    return p && p->bank && p->count && p->bank->generation==p->generation;
}
static int same_recipe(const ms_recipe *a, const ms_recipe *b)
{
    if (a->interaction!=b->interaction || a->routes!=b->routes || a->fold!=b->fold) return 0;
    if(a->filter.mode!=b->filter.mode||a->filter.cutoff!=b->filter.cutoff||
       a->filter.resonance!=b->filter.resonance||a->filter.drive!=b->filter.drive) return 0;
    if(a->interaction==MS_PAIRS)
        for(unsigned i=0;i<MS_PAIRS_COUNT;++i)
            if(a->pair[i].mode!=b->pair[i].mode||a->pair[i].amount!=b->pair[i].amount||
               a->pair[i].level!=b->pair[i].level) return 0;
    for(unsigned i=0;i<MS_LFOS;++i)
        if(a->lfo[i].increment!=b->lfo[i].increment || a->lfo[i].shape!=b->lfo[i].shape) return 0;
    for(unsigned i=0;i<MS_ENVS;++i) {
        const ms_mod_env *x=&a->env[i],*y=&b->env[i];
        if(x->attack!=y->attack||x->hold!=y->hold||x->decay!=y->decay||x->end!=y->end) return 0;
    }
    for(unsigned i=0;i<a->routes;++i) {
        const ms_route *x=&a->route[i],*y=&b->route[i];
        if(x->source!=y->source || x->target!=y->target || x->osc!=y->osc || x->amount!=y->amount) return 0;
    }
    for (unsigned i=0;i<MS_PCM_OSCS;++i) {
        const ms_osc_recipe *x=&a->osc[i], *y=&b->osc[i];
        if (!!x->enabled != !!y->enabled) return 0;
        if (x->enabled && (x->slot!=y->slot || x->gain!=y->gain ||
                           x->rate_q16!=y->rate_q16)) return 0;
        if(x->enabled) {
            const ms_wave *w=&a->wave[i],*z=&b->wave[i];
            if(w->mode!=z->mode) return 0;
            if(w->mode==MS_MODE_PCM) {
                const ms_pcm_edit *q=&a->pcm[i],*t=&b->pcm[i];
                if(q->start!=t->start||q->end!=t->end||q->loop!=t->loop||q->reverse!=t->reverse) return 0;
            }
            if(w->mode==MS_MODE_TABLE && (w->first!=z->first || w->cycles!=z->cycles ||
               w->scan!=z->scan || w->log2_size!=z->log2_size)) return 0;
            if(w->mode==MS_MODE_GRAIN) {
                const ms_grain *g=&a->grain[i],*h=&b->grain[i];
                if(g->position!=h->position||g->spread!=h->spread||g->density!=h->density||
                   g->pitch_jitter!=h->pitch_jitter||g->reverse!=h->reverse||g->scan!=h->scan||
                   g->log2_size!=h->log2_size||g->window!=h->window) return 0;
            }
        }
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
    if (mode==MS_RING) return n==2?mul(x[0],x[1]):0;
    int32_t y=0;
    for (unsigned i=0;i<n;++i) y+=x[i];
    return y;
}
int ms_freeze_root(ms_cache *c,const ms_plan *p,int16_t *dst,size_t cap)
{
    if (!c) return 0;
    *c=(ms_cache){0};
    if (!dst || !ms_plan_current(p) || p->recipe.routes || p->recipe.fold || p->wave_mask || p->grain_mask || p->recipe.filter.mode!=MS_FILTER_OFF || p->recipe.interaction==MS_PAIRS || p->pcm_edit_mask || p->missing_mask) return 0;
    const ms_pcm_sample *s[MS_PCM_OSCS];
    uint16_t g[MS_PCM_OSCS];
    for (unsigned i=0;i<p->count;++i) {
        const ms_osc_recipe *o=&p->recipe.osc[p->index[i]];
        s[i]=&p->bank->slot[o->slot]; g[i]=o->gain;
        if (ms_rate_hz(p->bank->sample_rate[o->slot])!=MS_AUDIO_RATE || o->rate_q16!=65536 || s[i]->frames!=s[0]->frames ||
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
    c->sample=*s[0]; c->sample.data=dst;c->sample.pcm8=0; c->valid=1;
    return 1;
}
int ms_voice_start(ms_voice *v,const ms_plan *p,uint32_t pitch,uint16_t velocity)
{
    if (!v) return 0;
    *v=(ms_voice){0};
    if (!pitch || !ms_plan_current(p)) return 0;
    for (unsigned i=0;i<p->count;++i) {
        unsigned k=p->index[i];
        const ms_osc_recipe *o=&p->recipe.osc[k];
        const ms_pcm_sample *s=(p->pcm_edit_mask&(1u<<k))?&p->region[k]:&p->bank->slot[o->slot];
        unsigned hz=p->recipe.wave[k].mode==MS_MODE_TABLE?MS_AUDIO_RATE:ms_rate_hz(p->bank->sample_rate[o->slot]);
        /* First shift the product to Q16: at most 48 bits. Multiplying
         * by <=44100 fits uint64_t. No divisions in the sample loop. */
        uint64_t step=((uint64_t)pitch*o->rate_q16>>16)*hz/MS_AUDIO_RATE;
        if (!step || step>UINT32_MAX || !ms_pcm_start(&v->osc[i],s,(uint32_t)step)) return 0;
        if((p->pcm_edit_mask&(1u<<k))&&p->recipe.pcm[k].reverse)
            v->osc[i].phase_q16=(uint64_t)(s->frames-1u)<<16;
        v->gain[i]=o->gain;
        if(p->grain_mask&(1u<<p->index[i])) v->osc[i].grain.rng=UINT32_C(0x6d2b79f5)^(p->index[i]+1u);
    }
    v->count=p->count; v->interaction=p->recipe.interaction; v->dry_plan=p;
    v->velocity=clamp_q15(velocity); v->active=1;
    return 1;
}
int ms_voice_start_frozen(ms_voice *v,const ms_plan *p,const ms_cache *c,uint32_t pitch,uint16_t velocity)
{
    if(!ms_cache_matches(c,p)) {if(v)*v=(ms_voice){0};return 0;}
    return ms_voice_start_sample(v,&c->sample,c->sample_rate,pitch,velocity);
}
int ms_voice_start_sample(ms_voice *v,const ms_pcm_sample *sample,unsigned hz,uint32_t pitch,uint16_t velocity)
{
    if (!v) return 0;
    *v=(ms_voice){0};
    if (!ms_rate_valid(hz)) return 0;
    uint32_t step=(uint32_t)((uint64_t)pitch*ms_rate_hz(hz)/MS_AUDIO_RATE);
    if (!ms_pcm_start(&v->osc[0],sample,step)) return 0;
    v->count=1; v->gain[0]=MS_PCM_ONE;
    v->velocity=clamp_q15(velocity); v->active=1;
    return 1;
}
static int32_t ms_clamp(int32_t x,int32_t lo,int32_t hi)
{ return x<lo?lo:x>hi?hi:x; }
static int32_t ms_lfo_value(uint32_t phase,unsigned shape)
{
    uint32_t q=phase>>16;
    if(shape==MS_SAW) return (int32_t)q-32768;
    if(shape==MS_SQUARE) return q<32768?32767:-32768;
    return q<32768?(int32_t)(q*2)-32768:98303-(int32_t)(q*2);
}
static int32_t ms_fold_sample(int32_t x,int32_t amount)
{
    if(!amount) return x;
    /* Drive to at most 4x, reflect at +/- full scale. */
    int32_t y=x+mul(x,amount)*3;
    while(y>32767 || y< -32768) {
        if(y>32767) y=65534-y;
        if(y< -32768) y=-65536-y;
    }
    return y;
}
/* Cyclic wave read: 32-bit phase with interpolation within each cycle,
 * then interpolation between adjacent cycles. No copied table in RAM. */
static int32_t ms_table_cycle(const ms_pcm_sample *s,uint32_t base,unsigned bits,uint32_t phase)
{
    unsigned shift=32u-bits;
    uint32_t i=phase>>shift, next=(i+1u)&((1u<<bits)-1u);
    uint32_t frac=(phase>>(shift-16u))&65535u;
    int32_t a=ms_pcm_at(s,base+i),b=ms_pcm_at(s,base+next);
    return (a*(int32_t)(65536u-frac)+b*(int32_t)frac)/65536;
}
static int32_t ms_table_next(ms_pcm_voice *v,const ms_wave *w,int32_t scan,int32_t pm)
{
    if(!v->active) return 0;
    uint32_t pos=(uint32_t)ms_clamp(scan,0,32768)*(w->cycles-1u);
    uint32_t index=pos>>15, frac=pos&32767u;
    uint32_t base=w->first+(index<<w->log2_size);
    uint32_t phase=(uint32_t)v->phase_q16+(uint32_t)ms_clamp(pm,-32768,32767)*UINT32_C(65536);
    int32_t a=ms_table_cycle(v->sample,base,w->log2_size,phase);
    if(frac && index+1u<w->cycles) {
        int32_t b=ms_table_cycle(v->sample,base+(1u<<w->log2_size),w->log2_size,phase);
        a=(a*(int32_t)(32768-frac)+b*(int32_t)frac)/32768;
    }
    /* Reference pitch: approx C4 at the FM1 output rate (168-frame period).
     * The PCM step remains the rate multiplier. Deliberate modulo phase. */
    v->phase_q16=(uint32_t)v->phase_q16+v->step_q16*UINT32_C(390);
    return a;
}
static uint32_t grain_rand(ms_grain_state *g)
{
    uint32_t x=g->rng;
    if(!x) x=UINT32_C(0x6d2b79f5);
    x^=x<<13; x^=x>>17; x^=x<<5;
    return g->rng=x;
}
/* Wrap across the selected source (not its PCM sustain loop). The common
 * case avoids division; extreme ratios use a bounded 32-bit remainder. */
static uint64_t grain_advance(uint64_t phase,uint64_t span,uint32_t step,unsigned reverse)
{
    if(!reverse) {
        uint64_t p=phase+step;
        if(p<span) return p;
        p-=span;
        return p<span?p:(uint32_t)p%(uint32_t)span;
    }
    if(phase>=step) return phase-step;
    uint64_t over=(uint64_t)step-phase;
    if(over<=span) return span-over;
    uint32_t rem=(uint32_t)over%(uint32_t)span;
    return rem?span-rem:0;
}
static int32_t grain_read(const ms_pcm_sample *s,uint64_t phase)
{
    uint32_t i=(uint32_t)(phase>>16),j=i+1u;
    if(j>=s->frames) j=0;
    uint32_t f=(uint32_t)phase&65535u;
    return (ms_pcm_at(s,i)*(int32_t)(65536u-f)+ms_pcm_at(s,j)*(int32_t)f)/65536;
}
static int32_t grain_next(ms_pcm_voice *v,const ms_grain *r,int32_t modulation)
{
    ms_grain_state *g=&v->grain;
    const ms_pcm_sample *s=v->sample;
    if(!v->active) return 0;
    uint32_t size=1u<<r->log2_size, half=size>>1;
    uint64_t span=(uint64_t)s->frames<<16;
    if(!g->countdown) {
        unsigned k=g->next, mask=1u<<k; g->next^=1u;
        int32_t pos=(int32_t)r->position+modulation;
        pos=ms_clamp(pos,0,32768);
        if(r->scan) pos=(pos+g->cursor)&32767;
        int32_t rnd=(int32_t)(grain_rand(g)>>16)-32768;
        pos=ms_clamp(pos+mul(rnd,r->spread),0,32768);
        g->phase[k]=((uint64_t)(s->frames-1u)*(uint32_t)pos<<1);
        rnd=(int32_t)(grain_rand(g)>>16)-32768;
        g->pitch[k]=(uint16_t)(32768+mul(rnd,r->pitch_jitter));
        if((grain_rand(g)>>17)<r->reverse) g->reverse|=(uint8_t)mask;
        else g->reverse&=(uint8_t)~mask;
        g->age[k]=0; g->live|=(uint8_t)mask;
        g->cursor=(uint16_t)(((uint32_t)g->cursor+(uint32_t)(int32_t)r->scan)&32767u);
        g->countdown=(uint16_t)(size-(half*r->density>>15));
    }
    --g->countdown;
    int32_t sum=0;
    for(unsigned k=0;k<2;++k) if(g->live&(1u<<k)) {
        uint32_t age=g->age[k], ramp=age<half?age:size-age;
        uint32_t w=ramp<<(16u-r->log2_size);
        if(r->window==MS_GRAIN_SOFT) w=w*w>>15;
        sum+=mul(grain_read(s,g->phase[k]),(int32_t)w);
        uint64_t step=(uint64_t)v->step_q16*g->pitch[k]>>15;
        g->phase[k]=grain_advance(g->phase[k],span,step>UINT32_MAX?UINT32_MAX:step?(uint32_t)step:1u,
                                  g->reverse&(1u<<k));
        if(++g->age[k]>=size) g->live&=(uint8_t)~(1u<<k);
    }
    return ms_clamp(sum,-32768,32767);
}
/* One shared elapsed-frame clock per note, no per-sample divisions.
 * Stage slopes are compiled in Q16; endpoints are exact, and products
 * are bounded by 0x80000000 because elapsed is inside the stage. */
int32_t ms_mod_env_value(const ms_plan *p,unsigned k,uint32_t t)
{
    if(!p||k>=MS_ENVS) return 0;
    const ms_mod_env *e=&p->recipe.env[k];
    if(t<e->attack) return (int32_t)((t*p->envelope[k].attack_step)>>16);
    t-=e->attack;
    if(t<e->hold) return 32768;
    t-=e->hold;
    if(t<e->decay) return 32768-(int32_t)((t*p->envelope[k].decay_step)>>16);
    return e->end;
}
/* Two half-rate integration steps per output frame, state-variable
 * topology. Coefficient f in [16,24576]/32768, damping in
 * [16384,49152]/32768. The conservative linear stability condition
 * f*f + 2*f*d < 4 holds across this rectangle. Bounded integrator
 * saturation additionally limits driven or audio-rate-modulated states.
 * Each signed multiply stays below INT32_MAX. */
int32_t ms_filter_tick(ms_filter_state *s,unsigned mode,int32_t x,int32_t cutoff,int32_t resonance,int32_t drive)
{
    x=ms_clamp(x,-32768,32767);
    if(mode==MS_FILTER_OFF||mode>MS_FILTER_NOTCH||!s) return x;
    cutoff=ms_clamp(cutoff,0,32768);
    resonance=ms_clamp(resonance,0,32768);
    drive=ms_clamp(drive,0,32768);
    int32_t f=16+mul(24560,cutoff),d=49152-resonance;
    if(drive) x=ms_clamp(x+mul(x,drive)*3,-32768,32767);
    int32_t low=ms_clamp(s->low,-32768,32767),band=ms_clamp(s->band,-32768,32767),high=0;
    for(unsigned i=0;i<2;++i) {
        low=ms_clamp(low+mul(f,band),-32768,32767);
        high=ms_clamp(x-low-mul(d,band),-32768,32767);
        band=ms_clamp(band+mul(f,high),-32768,32767);
    }
    s->low=low;s->band=band;
    if(mode==MS_FILTER_LP) return low;
    if(mode==MS_FILTER_HP) return high;
    if(mode==MS_FILTER_BP) return band;
    return ms_clamp(low+high,-32768,32767);
}
/* Inputs are weighted oscillator signals. Bound to signed PCM before
 * multiply: worst-case signed products fit 32 bits. Zero amount means
 * A only; full amount selects the entire interaction. ADD/DIFF scale B.
 * AM uses B as a unipolar envelope; RING is bipolar multiplication. */
int32_t ms_pair_mix(unsigned mode,int32_t a,int32_t b,int32_t amount)
{
    a=ms_clamp(a,-32768,32767);b=ms_clamp(b,-32768,32767);
    amount=ms_clamp(amount,0,32768);
    if(mode==MS_PAIR_ADD) return ms_clamp(a+mul(b,amount),-32768,32767);
    if(mode==MS_PAIR_DIFF) return ms_clamp(a-mul(b,amount),-32768,32767);
    if(mode==MS_PAIR_XFADE) return mul(a,32768-amount)+mul(b,amount);
    if(mode==MS_PAIR_AM) {
        int32_t carrier_gain=32768-mul(32768-((b+32768)>>1),amount);
        return mul(a,carrier_gain);
    }
    if(mode==MS_PAIR_RING) {
        int32_t ring=ms_clamp(mul(a,b),-32768,32767);
        return mul(a,32768-amount)+mul(ring,amount);
    }
    return a;
}
static int32_t ms_pairs_mix(const ms_plan *p,const int32_t *x,const int32_t *amount,const int32_t *level)
{
    int32_t y=0;
    for(unsigned i=0;i<MS_PAIRS_COUNT;++i) {
        unsigned mask=(p->osc_mask>>(2u*i))&3u;
        if(!mask) continue;
        int32_t a=x[2*i],b=x[2*i+1];
        const ms_pair *q=&p->recipe.pair[i];
        int32_t v=mask==3?ms_pair_mix(q->mode,a,b,(int32_t)q->amount+amount[i]):mask==1?a:b;
        y+=mul(v,ms_clamp((int32_t)q->level+level[i],0,32768));
    }
    return y;
}
/* Reverse uses the same fractional interpolation as forward PCM.
 * On looping underflow, wrap within the exclusive loop interval.
 * Normal playback and frozen playback retain ms_pcm_next unchanged. */
static int32_t ms_pcm_reverse_next(ms_pcm_voice *v)
{
    if(!v->active) return 0;
    const ms_pcm_sample *s=v->sample;
    uint64_t p=v->phase_q16;
    uint32_t i=(uint32_t)(p>>16),j=i+1u,f=(uint32_t)p&65535u;
    if(s->loop_end&&j==s->loop_end) j=s->loop_start;
    else if(j>=s->frames) j=i;
    int32_t y=(ms_pcm_at(s,i)*(int32_t)(65536u-f)+ms_pcm_at(s,j)*(int32_t)f)/65536;
    uint64_t lo=(uint64_t)s->loop_start<<16;
    if(s->loop_end&&p>=lo&&(uint64_t)v->step_q16>p-lo) {
        uint64_t span=(uint64_t)(s->loop_end-s->loop_start)<<16;
        uint32_t over=(uint32_t)((uint64_t)v->step_q16-(p-lo));
        uint64_t rem=over<span?over:(uint32_t)over%(uint32_t)span;
        v->phase_q16=lo+(rem?span-rem:0);
    } else if(p>=v->step_q16) v->phase_q16=p-v->step_q16;
    else v->active=0;
    return y;
}
int32_t ms_dry_tick(const ms_plan *p,ms_mod_state *st,ms_pcm_voice *const *osc,
                    const uint16_t *gain,unsigned count,unsigned interaction,unsigned *sounding)
{
    /* Frozen playback takes the cheapest path: one PCM reader, no graph. */
    if(!p && count==1 && gain[0]==32768) {
        *sounding=osc[0]->active!=0;
        return ms_pcm_next(osc[0]);
    }
    /* Common unmodulated PCM patch: no graph arrays, unused LFOs or
     * mode dispatch. Keep exact signed rounding and per-osc saturation
     * semantics of the general path. Trim/reverse/loop remain supported. */
    if(p && !p->route_mask && !p->wave_mask && !p->grain_mask && interaction==MS_ADD) {
        int32_t sum=0;
        *sounding=0;
        for(unsigned i=0;i<count;++i){
            ms_pcm_voice *v=osc[i];
            unsigned k=p->index[i];
            *sounding+=v->active!=0;
            int32_t raw=(p->pcm_edit_mask&(1u<<k))&&p->recipe.pcm[k].reverse?
                ms_pcm_reverse_next(v):ms_pcm_next(v);
            sum+=gain[i]==32768?raw:mul(raw,gain[i]);
        }
        int32_t y=ms_clamp(sum,-32768,32767);
        if(p->recipe.fold)y=ms_fold_sample(y,p->recipe.fold);
        if(p->recipe.filter.mode!=MS_FILTER_OFF)
            y=ms_filter_tick(&st->filter,p->recipe.filter.mode,y,p->recipe.filter.cutoff,
                             p->recipe.filter.resonance,p->recipe.filter.drive);
        return y;
    }
    int32_t x[MS_PCM_OSCS]={0};
    int32_t g[MS_PCM_OSCS]={0},rate[MS_PCM_OSCS]={0},fold=0;
    int32_t scan[MS_PCM_OSCS]={0},pm[MS_PCM_OSCS]={0};
    int32_t cutoff=0,resonance=0,drive=0;
    int32_t pair_amount[MS_PAIRS_COUNT]={0},pair_level[MS_PAIRS_COUNT]={0};
    if(p) {
        const ms_recipe *r=&p->recipe;
        fold=r->fold;
        cutoff=r->filter.cutoff;resonance=r->filter.resonance;drive=r->filter.drive;
        if(p->lfo_mask || p->audio_mask || p->env_mask) {
            int32_t lfo[MS_LFOS]={0}, env[MS_ENVS]={0};
            for(unsigned i=0;i<MS_LFOS;++i) if(p->lfo_mask&(1u<<i)) {
                lfo[i]=ms_lfo_value(st->phase[i],r->lfo[i].shape);
                st->phase[i]+=r->lfo[i].increment;
            }
            if(p->env_mask) {
                for(unsigned i=0;i<MS_ENVS;++i) if(p->env_mask&(1u<<i)) env[i]=ms_mod_env_value(p,i,st->age);
                if(st->age<3u*MS_ENV_MAX_FRAMES) ++st->age;
            }
            for(unsigned i=0;i<p->route_count;++i) {
                const ms_route *m=&r->route[p->route_index[i]];
                int32_t src=m->source<MS_LFOS?lfo[m->source]:
                    m->source<MS_SOURCE_ENV?st->prev[m->source-MS_SOURCE_OSC]:env[m->source-MS_SOURCE_ENV];
                int32_t d=mul(src,m->amount);
                if(m->target==MS_MOD_FOLD) fold+=d;
                else if(m->target==MS_MOD_GAIN) g[m->osc]+=d;
                else if(m->target==MS_MOD_RATE) rate[m->osc]+=d;
                else if(m->target==MS_MOD_SCAN) scan[m->osc]+=d;
                else if(m->target==MS_MOD_PHASE) pm[m->osc]+=d;
                else if(m->target==MS_MOD_CUTOFF) cutoff+=d;
                else if(m->target==MS_MOD_RESONANCE) resonance+=d;
                else if(m->target==MS_MOD_DRIVE) drive+=d;
                else if(m->target==MS_MOD_PAIR_AMOUNT) pair_amount[m->osc]+=d;
                else if(m->target==MS_MOD_PAIR_LEVEL) pair_level[m->osc]+=d;
            }
        }
    }
    *sounding=0;
    for(unsigned i=0;i<count;++i) {
        unsigned index=p?p->index[i]:i;
        ms_pcm_voice *v=osc[i];
        *sounding+=v->active!=0;
        uint32_t step=v->step_q16;
        if(rate[index]) {
            uint64_t k=(uint64_t)step*(uint32_t)ms_clamp(32768+rate[index],1,65535)>>15;
            v->step_q16=k>UINT32_MAX?UINT32_MAX:k?(uint32_t)k:1u;
        }
        int32_t raw;
        if(p && (p->wave_mask&(1u<<index))) {
            const ms_wave *w=&p->recipe.wave[index];
            raw=ms_table_next(v,w,(int32_t)w->scan+scan[index],pm[index]);
        } else if(p && (p->grain_mask&(1u<<index)))
            raw=grain_next(v,&p->recipe.grain[index],scan[index]);
        else if(p&&(p->pcm_edit_mask&(1u<<index))&&p->recipe.pcm[index].reverse)
            raw=ms_pcm_reverse_next(v);
        else raw=ms_pcm_next(v);
        x[interaction==MS_PAIRS?index:i]=mul(raw,ms_clamp((int32_t)gain[i]+g[index],0,32768));
        if(p && (p->audio_mask&(1u<<index))) st->prev[index]=(int16_t)raw;
        v->step_q16=step;
    }
    int32_t sum=p&&interaction==MS_PAIRS?ms_pairs_mix(p,x,pair_amount,pair_level):combine(x,count,interaction);
    int32_t y=ms_fold_sample(ms_clamp(sum,-32768,32767),ms_clamp(fold,0,32768));
    if(p&&p->recipe.filter.mode!=MS_FILTER_OFF)
        y=ms_filter_tick(&st->filter,p->recipe.filter.mode,y,cutoff,resonance,drive);
    return y;
}
void ms_voice_release(ms_voice *v) { if (v) v->released=1; }
int32_t ms_voice_next(ms_voice *v,const ms_live *l)
{
    if (!v || !v->active || !l) return 0;
    ms_pcm_voice *osc[MS_PCM_OSCS];
    for(unsigned i=0;i<v->count;++i) osc[i]=&v->osc[i];
    unsigned sounding;
    int32_t y=ms_dry_tick(v->dry_plan,&v->mod,osc,v->gain,v->count,v->interaction,&sounding);
    if (!sounding) { v->active=0; return 0; }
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
