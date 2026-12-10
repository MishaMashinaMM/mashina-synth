/* SPDX-License-Identifier: GPL-3.0-only */
#include "pool.h"

enum { MS_AMP_ATTACK,MS_AMP_DECAY,MS_AMP_SUSTAIN,MS_AMP_RELEASE };
#define MS_AMP_ONE UINT32_C(0x80000000)
void ms_adsr_default(ms_adsr *a){*a=(ms_adsr){10,300,24576,300,1};}
int ms_adsr_valid(const ms_adsr *a)
{return a&&a->enabled<=1&&a->attack_ms<=10000&&a->decay_ms<=10000&&a->release_ms<=10000&&a->sustain<=32768;}
static uint32_t amp_frames(unsigned ms){return (ms*441u+5u)/10u;}
static void amp_stage(ms_amp_state *a,unsigned stage,uint32_t target,unsigned ms)
{
    a->stage=(uint8_t)stage;a->left=amp_frames(ms);
    uint32_t delta=a->level>target?a->level-target:target-a->level;
    a->step=a->left?(delta/a->left+(delta%a->left!=0)):delta;
    if(!a->left)a->level=target;
}
static int amp_tick(ms_note *n,const ms_adsr *cfg)
{
    ms_amp_state *a=&n->amp;
    if(n->released&&a->stage!=MS_AMP_RELEASE)amp_stage(a,MS_AMP_RELEASE,0,cfg->release_ms);
    uint32_t sustain=(uint32_t)cfg->sustain<<16;
    if(a->stage==MS_AMP_ATTACK&&!a->left)amp_stage(a,MS_AMP_DECAY,sustain,cfg->decay_ms);
    if(a->stage==MS_AMP_DECAY&&!a->left)a->stage=MS_AMP_SUSTAIN;
    uint32_t target=a->stage==MS_AMP_ATTACK?MS_AMP_ONE:a->stage==MS_AMP_RELEASE?0:sustain;
    if(a->stage==MS_AMP_SUSTAIN)a->level=target;
    else if(a->left) {
        if(!--a->left)a->level=target;
        else if(a->level<target)a->level+=a->step<target-a->level?a->step:target-a->level;
        else a->level-=a->step<a->level-target?a->step:a->level-target;
    }
    n->env=(uint16_t)(a->level>>16);
    return a->stage!=MS_AMP_RELEASE||a->level!=0;
}
static int32_t pool_mul(int32_t a,int32_t b) { return a*b/32768; }
static uint16_t pool_q15(unsigned x) { return x>32768?32768:(uint16_t)x; }
static int32_t pool_clip(int32_t x) { return x>32767?32767:x< -32768? -32768:x; }
static void pool_drop(ms_pool *p,unsigned i)
{
    ms_note *n=&p->note[i];
    if (!n->active) return;
    for (unsigned j=0;j<n->count;++j) p->reader[n->reader[j]].owner=MS_NONE;
    *n=(ms_note){0};
}
void ms_pool_panic(ms_pool *p)
{
    for(unsigned t=0;t<MS_TRACKS;++t){p->shed_tail[t]=0;p->shed_frames[t]=0;}
    for (unsigned i=0;i<MS_NOTES;++i) p->note[i]=(ms_note){0};
    for (unsigned i=0;i<MS_READERS;++i) p->reader[i].owner=MS_NONE;
}
void ms_pool_init(ms_pool *p,unsigned notes,unsigned readers)
{
    *p=(ms_pool){0};
    p->note_budget=notes>MS_NOTES?MS_NOTES:(uint8_t)notes;
    p->reader_budget=readers>MS_READERS?MS_READERS:(uint8_t)readers;
    ms_pool_panic(p);
    for (unsigned i=0;i<MS_TRACKS;++i) {
        ms_part *t=&p->part[i];
        t->live=(ms_live){32768,32768,512,64};
        t->volume=32768; t->channel=(uint8_t)(i+1); t->enabled=1;
        t->high=127; t->vlow=1; t->vhigh=127; t->direct_slot=t->direct_choice=MS_NONE;
    }
}
void ms_pool_stop_track(ms_pool *p,unsigned track)
{
    if(track>=MS_TRACKS)return;
    p->shed_tail[track]=0;p->shed_frames[track]=0;
    for (unsigned i=0;i<MS_NOTES;++i)
        if (p->note[i].active && p->note[i].track==track) pool_drop(p,i);
}
void ms_pool_bank(ms_pool *p,const ms_bank *b)
{
    ms_pool_panic(p);
    p->bank=b; p->generation=b?b->generation:0;
    for (unsigned i=0;i<MS_TRACKS;++i) {
        ms_part *t=&p->part[i];
        t->cache=0;t->direct_slot=MS_NONE;
        t->plan=(ms_plan){0};
        if (t->configured && b) ms_plan_compile(&t->plan,b,&t->recipe);
    }
}
static int pool_current(const ms_pool *p)
{
    return p->bank && p->bank->generation==p->generation;
}
int ms_pool_patch(ms_pool *p,unsigned track,const ms_recipe *r,const ms_cache *c)
{
    if (track>=MS_TRACKS || !pool_current(p) || !r) return 0;
    ms_plan plan;
    if (!ms_plan_compile(&plan,p->bank,r) || (c && !ms_cache_matches(c,&plan))) return 0;
    ms_pool_stop_track(p,track);
    ms_part *t=&p->part[track];
    t->recipe=*r; t->plan=plan; t->cache=c; t->configured=1;t->direct_slot=MS_NONE;
    return 1;
}
int ms_pool_select_direct(ms_pool *p,unsigned t,unsigned k)
{
    if(!p||!pool_current(p)||t>=MS_TRACKS||k>=MS_SAMPLE_SLOTS||
       !ms_rate_valid(p->bank->sample_rate[k]))return 0;
    ms_pool_stop_track(p,t);p->part[t].cache=0;p->part[t].direct_slot=p->part[t].direct_choice=(uint8_t)k;
    return 1;
}
int ms_pool_edit_patch(ms_pool *p,unsigned t,const ms_recipe *r)
{
    if(!p||t>=MS_TRACKS||!r)return 0;
    ms_part *a=&p->part[t];
    if(a->direct_slot<MS_SAMPLE_SLOTS) {
        ms_plan plan;
        if(!pool_current(p)||!ms_plan_compile(&plan,p->bank,r))return 0;
        a->recipe=*r;a->plan=plan;a->configured=1;return 1;
    }
    return ms_pool_patch(p,t,r,0);
}
int ms_pool_select_synth(ms_pool *p,unsigned t)
{
    if(!p||!pool_current(p)||t>=MS_TRACKS||!p->part[t].configured)return 0;
    return ms_pool_patch(p,t,&p->part[t].recipe,0);
}
unsigned ms_pool_notes(const ms_pool *p)
{
    unsigned n=0;
    for (unsigned i=0;i<MS_NOTES;++i) n+=p->note[i].active!=0;
    return n;
}
unsigned ms_pool_track_notes(const ms_pool *p,unsigned track)
{
    unsigned n=0;
    for(unsigned i=0;i<MS_NOTES;++i)
        n+=p->note[i].active && p->note[i].track==track;
    return n;
}
void ms_pool_performance_limits(ms_pool *p)
{
    ms_pool_panic(p);
    p->note_budget=MS_NOTES; p->reader_budget=MS_READERS;
    p->cost_budget=MS_DEFAULT_COST_BUDGET;
    for(unsigned i=0;i<MS_TRACKS;++i) p->part[i].note_limit=MS_PER_TRACK;
}
unsigned ms_pool_readers(const ms_pool *p)
{
    unsigned n=0;
    for (unsigned i=0;i<MS_READERS;++i) n+=p->reader[i].owner!=MS_NONE;
    return n;
}
/* Conservative relative work estimates, NOT measured cycles. Compile-time
 * shape of the graph; no per-frame bookkeeping or additional readers. */
unsigned ms_plan_cost(const ms_plan *p)
{
    if(!ms_plan_current(p)) return 0;
    unsigned cost=2;
    for(unsigned i=0;i<p->count;++i) {
        unsigned k=p->index[i];
        cost+=(p->grain_mask&(1u<<k))?6:(p->wave_mask&(1u<<k))?4:2;
        if((p->pcm_edit_mask&(1u<<k))&&p->recipe.pcm[k].reverse) ++cost;
    }
    const ms_recipe *r=&p->recipe;
    cost+=p->route_count;
    for(unsigned i=0;i<MS_LFOS;++i)cost+=(p->lfo_mask>>i)&1u;
    for(unsigned i=0;i<MS_ENVS;++i)cost+=(p->env_mask>>i)&1u;
    for(unsigned i=0;i<MS_PCM_OSCS;++i)cost+=(p->audio_mask>>i)&1u;
    if(r->fold) ++cost;
    if(r->interaction==MS_PAIRS) cost+=2;
    else if(r->interaction==MS_RING) ++cost;
    if(r->filter.mode!=MS_FILTER_OFF) cost+=4;
    return cost;
}
unsigned ms_pool_cost(const ms_pool *p)
{
    unsigned cost=0;
    for(unsigned i=0;i<MS_NOTES;++i) if(p->note[i].active) cost+=p->note[i].cost;
    return cost;
}
int ms_pool_set_cost_budget(ms_pool *p,unsigned cost)
{
    if(!p||cost>65535||ms_pool_notes(p)) return 0;
    p->cost_budget=(uint16_t)cost;return 1;
}
unsigned ms_pool_note_on(ms_pool *p,unsigned track,unsigned key,unsigned velocity,uint32_t pitch)
{
    if (track>=MS_TRACKS || key>127 || velocity>127 || !pitch) return 0;
    if (!velocity) { ms_pool_note_off(p,track,key); return 0; }
    if (!pool_current(p)) { ms_pool_panic(p); return 0; }
    ms_part *t=&p->part[track];
    unsigned direct=t->direct_slot<MS_SAMPLE_SLOTS;
    if (!t->enabled || (!direct&&!ms_plan_current(&t->plan))) return 0;
    ms_voice temp;uint16_t vel=(uint16_t)(velocity*32768u/127u);
    int ok=direct?ms_voice_start_sample(&temp,&p->bank->slot[t->direct_slot],p->bank->sample_rate[t->direct_slot],pitch,vel):
        t->cache?ms_voice_start_frozen(&temp,&t->plan,t->cache,pitch,vel):ms_voice_start(&temp,&t->plan,pitch,vel);
    unsigned cost=(direct||t->cache)?MS_FROZEN_COST:ms_plan_cost(&t->plan);
    if (!ok || !cost || temp.count>p->reader_budget || !p->note_budget ||
        (p->cost_budget&&cost>p->cost_budget)) return 0;
    /* Retrigger policy: replace the same note; otherwise never steal held
     * notes. Reclaim released tails only, quietest first. */
    unsigned notes=ms_pool_notes(p), readers=ms_pool_readers(p), used=ms_pool_cost(p);
    unsigned track_notes=ms_pool_track_notes(p,track);
    unsigned limit=t->note_limit?t->note_limit:p->note_budget;
    unsigned victims[MS_NOTES], nv=0;
    uint32_t mask=0;
    for (unsigned i=0;i<MS_NOTES;++i) {
        ms_note *n=&p->note[i];
        if (n->active && n->track==track && n->key==key) {
            victims[nv++]=i; mask|=UINT32_C(1)<<i; --notes; --track_notes; readers-=n->count; used-=n->cost;
        }
    }
    while (track_notes>=limit || notes>=p->note_budget || readers+temp.count>p->reader_budget ||
           (p->cost_budget&&used+cost>p->cost_budget)) {
        unsigned best=MS_NONE;
        for (unsigned i=0;i<MS_NOTES;++i) {
            const ms_note *n=&p->note[i];
            if (!n->active || !n->released || (mask&(UINT32_C(1)<<i))) continue;
            if(track_notes>=limit && n->track!=track) continue;
            if (best==MS_NONE || n->env<p->note[best].env ||
                (n->env==p->note[best].env && (uint32_t)(p->age-n->age)>(uint32_t)(p->age-p->note[best].age))) best=i;
        }
        if (best==MS_NONE) return 0; /* admission is atomic on rejection */
        mask|=UINT32_C(1)<<best; victims[nv++]=best; --notes; readers-=p->note[best].count; used-=p->note[best].cost;
        if(p->note[best].track==track) --track_notes;
    }
    for (unsigned j=0;j<nv;++j) pool_drop(p,victims[j]);
    unsigned i=0;
    while (i<MS_NOTES && p->note[i].active) ++i;
    if (i==MS_NOTES) return 0;
    ms_note *n=&p->note[i];
    *n=(ms_note){0};
    n->track=(uint8_t)track; n->key=(uint8_t)key; n->count=temp.count;
    n->interaction=temp.interaction; n->velocity=temp.velocity; n->age=++p->age;
    n->frozen=(uint8_t)(direct||t->cache!=0); n->cost=(uint8_t)cost;
    unsigned ri=0;
    for (unsigned j=0;j<n->count;++j) {
        while (p->reader[ri].owner!=MS_NONE) ++ri;
        p->reader[ri].owner=(uint8_t)i; p->reader[ri].pcm=temp.osc[j];
        p->reader[ri].gain=temp.gain[j]; n->reader[j]=(uint8_t)ri++;
    }
    if(t->adsr.enabled)amp_stage(&n->amp,MS_AMP_ATTACK,MS_AMP_ONE,t->adsr.attack_ms);
    n->active=1;
    return 1;
}
void ms_pool_note_off(ms_pool *p,unsigned track,unsigned key)
{
    for (unsigned i=0;i<MS_NOTES;++i)
        if (p->note[i].active && p->note[i].track==track && p->note[i].key==key)
            p->note[i].released=1;
}
uint32_t ms_midi_pitch(unsigned key)
{
    static const uint32_t ratio[12]={65536,69433,73562,77936,82570,87480,92682,98193,104032,110218,116772,123715};
    if (key>127) return 0;
    int delta=(int)key-60, oct=delta/12, semi=delta%12;
    if (semi<0) { semi+=12; --oct; }
    return oct<0?ratio[semi]>>(-oct):ratio[semi]<<oct;
}
unsigned ms_pool_midi_on(ms_pool *p,unsigned channel,unsigned key,unsigned velocity)
{
    if (channel<1 || channel>16 || key>127 || velocity>127) return 0;
    if (!velocity) { ms_pool_midi_off(p,channel,key); return 0; }
    unsigned n=0;
    for (unsigned i=0;i<MS_TRACKS;++i) {
        const ms_part *t=&p->part[i];
        if (t->channel==channel && key>=t->low && key<=t->high &&
            velocity>=t->vlow && velocity<=t->vhigh)
            n+=ms_pool_note_on(p,i,key,velocity,ms_midi_pitch(key));
    }
    return n;
}
void ms_pool_midi_off(ms_pool *p,unsigned channel,unsigned key)
{
    if (channel<1 || channel>16 || key>127) return;
    for (unsigned i=0;i<MS_TRACKS;++i)
        if (p->part[i].channel==channel) ms_pool_note_off(p,i,key);
}
static inline int32_t pool_tick(ms_pool *p,unsigned i,ms_note *n,const ms_part *part,
                                ms_pcm_voice *const *osc,const uint16_t *gain)
{
    const ms_live *l=&part->live;
    unsigned sounding;
    int32_t y=ms_dry_tick(n->frozen?0:&part->plan,&n->mod,
                          osc,gain,n->count,n->interaction,&sounding);
    if (!sounding) { pool_drop(p,i); return 0; }
    if(part->adsr.enabled) {
        if(!amp_tick(n,&part->adsr)){pool_drop(p,i);return 0;}
    } else if (n->released) {
        unsigned s=pool_q15(l->release);
        if (!s || s>=n->env) { pool_drop(p,i); return 0; }
        n->env=(uint16_t)(n->env-s);
    } else n->env=pool_q15((unsigned)n->env+pool_q15(l->attack));
    unsigned cutoff=pool_q15(l->cutoff);
    if(cutoff==32768)n->filter=y;
    else n->filter+=pool_mul(y-n->filter,cutoff);
    int32_t v=n->env==32768?n->filter:pool_mul(n->filter,n->env);
    if(n->velocity!=32768)v=pool_mul(v,n->velocity);
    return l->level==32768?v:pool_mul(v,pool_q15(l->level));
}
static void pool_readers(ms_pool *p,const ms_note *n,ms_pcm_voice **osc,uint16_t *gain)
{
    for(unsigned j=0;j<n->count;++j){
        ms_reader *r=&p->reader[n->reader[j]];
        osc[j]=&r->pcm;gain[j]=r->gain;
    }
}
static int32_t pool_next(ms_pool *p,unsigned i)
{
    ms_note *n=&p->note[i];
    ms_pcm_voice *osc[MS_PCM_OSCS];uint16_t gain[MS_PCM_OSCS];
    pool_readers(p,n,osc,gain);
    int32_t v=pool_tick(p,i,n,&p->part[n->track],osc,gain);
    if(n->active)n->last=v;
    return v;
}
static void pool_render_note(ms_pool *p,unsigned i,int32_t *out,size_t frames)
{
    ms_note *n=&p->note[i];const ms_part *part=&p->part[n->track];
    ms_pcm_voice *osc[MS_PCM_OSCS];uint16_t gain[MS_PCM_OSCS];
    pool_readers(p,n,osc,gain);
    int32_t last=0;
    for(size_t f=0;f<frames&&n->active;++f){
        last=pool_tick(p,i,n,part,osc,gain);out[f]+=last;
    }
    if(n->active)n->last=last;
}
unsigned ms_pool_render_track(ms_pool *p,unsigned track,int32_t *out,size_t frames)
{
    unsigned count=0;
    if (!pool_current(p)) ms_pool_panic(p);
    for (size_t f=0;f<frames;++f) out[f]=0;
    if (track>=MS_TRACKS) return 0;
    for (unsigned i=0;i<MS_NOTES;++i) {
        if (!p->note[i].active || p->note[i].track!=track) continue;
        ++count;
        pool_render_note(p,i,out,frames);
    }
    return count+ms_pool_render_tail(p,track,out,frames);
}
unsigned ms_pool_has_tail(const ms_pool *p)
{
    for(unsigned t=0;t<MS_TRACKS;++t)if(p->shed_frames[t])return 1;
    return 0;
}
unsigned ms_pool_render_tail(ms_pool *p,unsigned t,int32_t *out,size_t frames)
{
    if(t>=MS_TRACKS||!p->shed_frames[t])return 0;
    for(size_t f=0;f<frames&&p->shed_frames[t];++f){
        out[f]+=p->shed_tail[t]*(int32_t)p->shed_frames[t]/16;
        --p->shed_frames[t];
    }
    if(!p->shed_frames[t])p->shed_tail[t]=0;
    return 1;
}
void ms_pool_render(ms_pool *p,int16_t *out,size_t frames)
{
    if (!pool_current(p)) ms_pool_panic(p);
    for (size_t f=0;f<frames;++f) {
        int32_t l=0,r=0;
        for (unsigned i=0;i<MS_NOTES;++i) if (p->note[i].active) {
            const ms_part *t=&p->part[p->note[i].track];
            int32_t x=pool_next(p,i);
            int32_t pan=t->pan;
            x=pool_mul(x,pool_q15(t->volume));
            l+=pool_mul(x,32768-(pan>0?pan:0));
            r+=pool_mul(x,32768+(pan<0?pan:0));
        }
        for(unsigned t=0;t<MS_TRACKS;++t)if(p->shed_frames[t]){
            int32_t x=0;ms_pool_render_tail(p,t,&x,1);
            const ms_part *part=&p->part[t];int32_t pan=part->pan;
            x=pool_mul(pool_clip(x),pool_q15(part->volume));
            l+=pool_mul(x,32768-(pan>0?pan:0));r+=pool_mul(x,32768+(pan<0?pan:0));
        }
        out[2*f]=(int16_t)pool_clip(l); out[2*f+1]=(int16_t)pool_clip(r);
    }
}

/* The only shared mutable state during rendering is disjoint ownership:
 * each note and every reader it owns are written by exactly one worker.
 * No worker performs global panic, admission, graph edits or allocation. */
uint32_t ms_pool_active_mask(const ms_pool *p)
{
    uint32_t mask=0;
    for(unsigned i=0;i<MS_NOTES;++i)if(p->note[i].active)mask|=UINT32_C(1)<<i;
    return mask;
}
uint32_t ms_pool_split_mask(const ms_pool *p,uint32_t active,unsigned secondary_cost)
{
    uint32_t result=0;unsigned primary=0;
    while(active){
        unsigned best=MS_NONE;
        for(unsigned i=0;i<MS_NOTES;++i)if((active>>i)&1u)
            if(best==MS_NONE||p->note[i].cost>p->note[best].cost)best=i;
        if(best==MS_NONE)break;
        uint32_t bit=UINT32_C(1)<<best;
        active&=~bit;
        unsigned weight=p->note[best].cost;
        if(secondary_cost<primary){result|=bit;secondary_cost+=weight;}
        else primary+=weight;
    }
    return result;
}
void ms_pool_render_mask(ms_pool *p,uint32_t mask,int32_t *out,size_t stride,size_t frames,unsigned counts[MS_TRACKS])
{
    for(unsigned t=0;t<MS_TRACKS;++t){
        counts[t]=0;
        for(size_t f=0;f<frames;++f)out[t*stride+f]=0;
    }
    for(unsigned i=0;i<MS_NOTES;++i)if((mask>>i)&1u){
        ms_note *n=&p->note[i];
        if(!n->active||n->track>=MS_TRACKS)continue;
        unsigned t=n->track;++counts[t];
        pool_render_note(p,i,out+t*stride,frames);
    }
}
unsigned ms_pool_trim_cost(ms_pool *p,unsigned target)
{
    unsigned removed=0,work=ms_pool_cost(p);
    while(work>target){
        unsigned best=MS_NONE;
        for(unsigned i=0;i<MS_NOTES;++i){
            const ms_note *n=&p->note[i];
            if(!n->active)continue;
            if(best==MS_NONE){best=i;continue;}
            const ms_note *b=&p->note[best];
            if(n->released!=b->released){if(n->released)best=i;}
            else if(n->released&&n->env!=b->env){if(n->env<b->env)best=i;}
            else if((uint32_t)(p->age-n->age)>(uint32_t)(p->age-b->age))best=i;
        }
        if(best==MS_NONE)break;
        ms_note *v=&p->note[best];unsigned t=v->track;
        p->shed_tail[t]=p->shed_tail[t]*(int32_t)p->shed_frames[t]/16+v->last;
        p->shed_frames[t]=16;
        work-=v->cost;pool_drop(p,best);++removed;
    }
    return removed;
}
/* Cost units are estimates, not a fixed note ceiling. Grow only under
 * demonstrated demand; reduce the actual workload on repeated pressure.
 * Idle time cannot qualify a higher-than-baseline cap. */
void ms_pool_govern(ms_pool *p,ms_governor *g,int over,int hot,int under,int shed,unsigned mode)
{
    unsigned baseline=mode==2?32u:mode==1?20u:16u;
    unsigned maximum=mode==2?MS_DEFAULT_COST_BUDGET:mode==1?64u:48u;
    unsigned work=ms_pool_cost(p);
    if(!g->cap||g->mode!=mode){g->mode=(uint8_t)mode;g->cap=(uint16_t)baseline;g->calm=g->hot=0;}
    if(shed||over||hot){
        g->calm=0;
        if(work&&(shed||++g->hot>=(hot?2u:8u))){
            unsigned step=shed?(work+4u)/5u:2u;
            unsigned target=work>step?work-step:1u;
            if(target<g->cap)g->cap=(uint16_t)target;
            /* Do not cut held notes for an isolated ordinary busy half. */
            if(shed||hot)ms_pool_trim_cost(p,g->cap);
            g->hot=0;
        }
    }else{
        g->hot=0;
        if(under&&(g->cap<baseline||work+8u>=g->cap)){
            if(++g->calm>=24u){
                unsigned cap=g->cap+2u;
                g->cap=(uint16_t)(cap>maximum?maximum:cap);
                g->calm=0;
            }
        }else g->calm=0;
    }
    /* A single expensive recipe may be auditioned after idle recovery.
     * Admission remains weighted, and the measured governor can shed it. */
    p->cost_budget=g->cap;
}
