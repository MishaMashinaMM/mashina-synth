/* SPDX-License-Identifier: GPL-3.0-only */
#include "control_pages.h"
#include "pcm_page.h"
#include "filter_page.h"
#include "pair_page.h"
static const uint32_t ms_ui_rates[101]={974,1061,1155,1257,1369,1491,1624,1768,1925,2096,2283,2485,2706,2947,3209,3494,3805,4143,4512,4913,5350,5825,6343,6907,7521,8190,8918,9711,10574,11514,12538,13652,14866,16188,17627,19194,20900,22758,24782,26985,29384,31996,34841,37938,41311,44984,48983,53338,58080,63244,68866,74989,81656,88915,96820,105428,114801,125007,136121,148222,161400,175749,191374,208388,226914,247088,269055,292975,319022,347385,378269,411898,448518,488393,531813,579094,630578,686639,747684,814156,886538,965355,1051179,1144633,1246396,1357206,1477867,1609256,1752326,1908115,2077755,2262476,2463620,2682646,2921145,3180847,3463638,3771570,4106879,4471998,4869577};
unsigned ms_control_rate_centi_hz(unsigned k)
{return k<=100?(unsigned)(((uint64_t)ms_ui_rates[k]*4410000u+UINT64_C(2147483648))>>32):0;}
static const char *const ms_ui_shapes[]={"TRI","SAW","SQUARE"};
static const char *const ms_ui_types[]={"PCM","TABLE","GRAIN"};
/* Shared traversal and gauge ordering, not the serialized source IDs. */
static const uint8_t ms_ui_source_order[]={MS_ROUTE_OFF,0,1,2,3,8,9,10,11,4,5,6,7};
static const char *const ms_ui_src[]={"LFO 1","LFO 2","LFO 3","LFO 4","OSC 1","OSC 2","OSC 3","OSC 4","ENV 1","ENV 2","ENV 3","ENV 4"};
static const char *const ms_ui_dst[]={"LEVEL","PITCH","FOLD","SCAN","PHASE","CUTOFF","RES","DRIVE","AMOUNT","LEVEL"};
static const char *const ms_ui_units[]={"OSC 1","OSC 2","OSC 3","OSC 4"};
static int32_t ms_ui_limit(int32_t x,int32_t lo,int32_t hi){return x<lo?lo:x>hi?hi:x;}
static unsigned ms_ui_rate_pos(uint32_t inc)
{unsigned k=0;while(k<100&&inc>ms_ui_rates[k]+(ms_ui_rates[k+1]-ms_ui_rates[k])/2)++k;return k;}
unsigned ms_control_count(unsigned s){return s==MS_UI_SEL?2:s==MS_UI_ENV?5:s==MS_UI_LFO?3:s==MS_UI_HOME?2:0;}
const char *ms_control_title(unsigned s,unsigned p)
{
    static const char *const sel[]={"SOURCES","PLAYBACK"},*const env[]={"AMPLITUDE","MOD 1","MOD 2","MOD 3","MOD 4"},*const lfo[]={"1-2","3-4","MOD MATRIX"};
    return p>=ms_control_count(s)?"":s==MS_UI_SEL?sel[p]:s==MS_UI_ENV?env[p]:s==MS_UI_LFO?lfo[p]:p?"OSC MIX":"CONTROLS";
}
static int ms_ui_slot(const ms_bank *b,unsigned k){return k<MS_SAMPLE_SLOTS&&ms_pcm_valid(&b->slot[k]);}
static unsigned ms_ui_next_slot(const ms_bank *b,unsigned old,int dir,unsigned off)
{
    int k=old<64?(int)old:-1;
    if(dir>0){for(int i=k+1;i<64;++i)if(ms_ui_slot(b,(unsigned)i))return (unsigned)i;}
    else {for(int i=k-1;i>=0;--i)if(ms_ui_slot(b,(unsigned)i))return (unsigned)i;if(off)return MS_NONE;}
    return old;
}
static int ms_ui_source_ok(const ms_recipe *r,unsigned s){return s<MS_SOURCES&&(s<MS_SOURCE_OSC||s>=MS_SOURCE_ENV||r->osc[s-MS_SOURCE_OSC].enabled);}
static unsigned ms_ui_units_count(const ms_recipe *r,unsigned d)
{
    if(d==MS_MOD_GAIN||d==MS_MOD_RATE||d==MS_MOD_SCAN||d==MS_MOD_PHASE)return 4;
    if(d>=MS_MOD_PAIR_AMOUNT)return r->interaction==MS_PAIRS?2:0;
    if(d>=MS_MOD_CUTOFF&&d<=MS_MOD_DRIVE)return r->filter.mode!=MS_FILTER_OFF?1:0;
    return d==MS_MOD_FOLD?1:0;
}
static int ms_ui_unit_ok(const ms_recipe *r,unsigned d,unsigned k)
{
    if(k>=ms_ui_units_count(r,d))return 0;
    if(d==MS_MOD_GAIN||d==MS_MOD_RATE||d==MS_MOD_SCAN||d==MS_MOD_PHASE) {
        if(!r->osc[k].enabled)return 0;
        if(d==MS_MOD_SCAN&&r->wave[k].mode==MS_MODE_PCM)return 0;
        if(d==MS_MOD_PHASE&&r->wave[k].mode!=MS_MODE_TABLE)return 0;
    }
    return 1;
}
static unsigned ms_ui_first_unit(const ms_recipe *r,unsigned d)
{for(unsigned k=0;k<ms_ui_units_count(r,d);++k)if(ms_ui_unit_ok(r,d,k))return k;return MS_NONE;}
static ms_route ms_ui_route(const ms_recipe *r,unsigned k)
{return k<r->routes?r->route[k]:(ms_route){MS_ROUTE_OFF,MS_MOD_GAIN,0,0};}
static void ms_ui_store_route(ms_recipe *r,unsigned k,ms_route m)
{while(r->routes<=k)r->route[r->routes++]=(ms_route){MS_ROUTE_OFF,0,0,0};r->route[k]=m;}
static void ms_ui_cell(ms_control_cell *c,const char *l,const char *u,const char *n,int32_t x,int32_t lo,int32_t hi,unsigned kind,unsigned active)
{*c=(ms_control_cell){l,u,n,x,lo,hi,(uint8_t)kind,(uint8_t)active};}
/* Tuning uses the existing Q16 rate field; no project-format change.
 * Represent tuning as nearest semitone and -50..+49 cents (unique split). */
static const uint32_t ms_cent_ratio[100]={65536,65574,65612,65650,65688,65726,65764,65802,65840,65878,65916,65954,65992,66030,66068,66106,66144,66183,66221,66259,66297,66336,66374,66412,66451,66489,66528,66566,66605,66643,66682,66720,66759,66797,66836,66874,66913,66952,66990,67029,67068,67107,67145,67184,67223,67262,67301,67340,67378,67417,67456,67495,67534,67573,67612,67651,67691,67730,67769,67808,67847,67886,67926,67965,68004,68043,68083,68122,68161,68201,68240,68280,68319,68359,68398,68438,68477,68517,68556,68596,68635,68675,68715,68755,68794,68834,68874,68914,68953,68993,69033,69073,69113,69153,69193,69233,69273,69313,69353,69393};
static uint32_t ms_edit_pitch(int cents)
{
    int semi=cents/100,fine=cents%100;
    if(fine<0){fine+=100;--semi;}
    int oct=semi/12,note=semi%12;
    if(note<0){note+=12;--oct;}
    static const uint32_t semitone[12]={65536,69433,73562,77936,82570,87480,92682,98193,104032,110218,116772,123715};
    uint32_t r=(uint32_t)(((uint64_t)semitone[note]*ms_cent_ratio[fine]+32768u)>>16);
    return oct<0?(r+(1u<<(-oct-1)))>>(-oct):r<<oct;
}
static int ms_edit_cents(uint32_t rate)
{
    if(!rate)return 0;
    int lo=-3650,hi=3649;
    while(lo<hi){int m=lo+(hi-lo)/2;if(ms_edit_pitch(m)<rate)lo=m+1;else hi=m;}
    if(lo> -3650&&rate<=ms_edit_pitch(lo)&&rate>=ms_edit_pitch(lo-1)&&
       rate-ms_edit_pitch(lo-1)<=ms_edit_pitch(lo)-rate)--lo;
    return lo;
}
static int ms_edit_coarse(int cents){return (cents+3650)/100-36;}
static unsigned ms_edit_frames(const ms_pool *p,const ms_recipe *r,unsigned osc)
{
    unsigned slot=r->osc[osc].slot;
    return ms_ui_slot(p->bank,slot)?p->bank->slot[slot].frames:0;
}
static unsigned ms_edit_table_bits(unsigned frames)
{
    unsigned b=4;while(b<11&&(1u<<(b+1))<=frames)++b;return b;
}
static unsigned ms_edit_cycles(unsigned frames,unsigned bits)
{
    unsigned n=frames>>bits;return n>256?256:n;
}
static void ms_edit_fit_table(ms_recipe *r,unsigned osc,unsigned frames)
{
    ms_wave *w=&r->wave[osc];
    if(frames<16){w->mode=MS_MODE_PCM;return;}
    if(w->log2_size<4||w->log2_size>11||!w->cycles) {
        w->first=0;w->log2_size=(uint8_t)ms_edit_table_bits(frames);
        if(w->log2_size>7)w->log2_size=7;
        w->cycles=(uint16_t)ms_edit_cycles(frames,w->log2_size);
    }
    if((1u<<w->log2_size)>frames)w->log2_size=(uint8_t)ms_edit_table_bits(frames);
    if(w->first>frames-(1u<<w->log2_size))w->first=frames-(1u<<w->log2_size);
    unsigned cap=ms_edit_cycles(frames-w->first,w->log2_size);
    if(w->cycles>cap)w->cycles=(uint16_t)cap;
    if(!w->cycles)w->cycles=1;
}
unsigned ms_edit_count(const ms_pool *p,unsigned t,unsigned target)
{
    if(!p||t>=MS_TRACKS||target>=MS_EDIT_TARGETS)return 1;
    if(target==MS_EDIT_PATCH)return 3;
    const ms_recipe *r=&p->part[t].recipe;
    if(!r->osc[target].enabled)return 1;
    return r->wave[target].mode==MS_MODE_GRAIN?3:2;
}
const char *ms_edit_title(const ms_pool *p,unsigned t,unsigned target,unsigned page)
{
    if(target==MS_EDIT_PATCH) {
        static const char *const labels[]={"FILTER","INTERACTION","MIX"};
        return labels[page<3?page:0];
    }
    if(!page)return "OSCILLATOR";
    unsigned mode=p->part[t].recipe.wave[target].mode;
    return mode==MS_MODE_PCM?"PCM":mode==MS_MODE_TABLE?"TABLE":page==1?"GRAIN 1":"GRAIN 2";
}
static void ms_edit_param(ms_control_cell *c,const ms_grain_control *q,const char *name,const char *unit,int32_t value,int32_t lo,int32_t hi)
{
    ms_ui_cell(c,q->label,unit,name,value,lo,hi,q->kind,hi>lo);
}
static int ms_edit_get(const ms_pool *p,unsigned t,unsigned target,unsigned page,unsigned k,ms_control_cell *c)
{
    if(target>=MS_EDIT_TARGETS||page>=ms_edit_count(p,t,target)||k>=4)return 0;
    const ms_recipe *r=&p->part[t].recipe;
    ms_ui_cell(c,"","",0,0,0,0,MS_BAR_TEXT,0);
    if(target==MS_EDIT_PATCH) {
        if(!page) {
            const ms_grain_control *q=&ms_filter_controls[k];int32_t v=ms_filter_get(&r->filter,k);
            ms_edit_param(c,q,k?0:ms_filter_names[v],k?"%":"",v,q->min,q->max);
        } else {
            const ms_grain_control *q=&ms_pair_controls[page-1][k];
            int32_t v=ms_pair_get(r,page-1,k);
            if(r->interaction!=MS_PAIRS) {
                if(page==1)v=(k&1)?32768:MS_PAIR_ADD;
                else if(k<2)v=32768;
            }
            ms_edit_param(c,q,page==1&&!(k&1)?ms_pair_names[v]:0,q->kind==MS_BAR_UNIPOLAR?"%":"",v,q->min,q->max);
        }
        return 1;
    }
    const ms_osc_recipe *o=&r->osc[target];const ms_wave *w=&r->wave[target];
    if(!o->enabled){if(!k)ms_ui_cell(c,"MODE","","OFF",0,0,0,MS_BAR_TEXT,0);return 1;}
    unsigned frames=ms_edit_frames(p,r,target);
    if(!page) {
        int cents=ms_edit_cents(o->rate_q16),coarse=ms_edit_coarse(cents);
        if(!k)ms_ui_cell(c,"MODE","",ms_ui_types[w->mode],w->mode,0,2,MS_BAR_SELECTOR,1);
        else if(k==1)ms_ui_cell(c,"LEVEL","%",0,o->gain,0,32768,MS_BAR_UNIPOLAR,1);
        else if(k==2)ms_ui_cell(c,"COARSE","st",0,coarse,-36,36,MS_BAR_BIPOLAR,1);
        else ms_ui_cell(c,"FINE","ct",0,cents-coarse*100,-50,49,MS_BAR_BIPOLAR,1);
    } else if(w->mode==MS_MODE_PCM) {
        const ms_pcm_edit *e=&r->pcm[target];const ms_grain_control *q=&ms_pcm_controls[k];
        int32_t v=ms_pcm_edit_get(e,k),lo=q->min,hi=q->max;
        if(!k)hi=ms_pcm_edit_get(e,1)-1;
        if(k==1)lo=e->start+1;
        const char *name=k==2?ms_pcm_loop_names[v]:k==3?(v?"REV":"FWD"):0;
        ms_edit_param(c,q,name,k<2?"%":"",v,lo,hi);
    } else if(w->mode==MS_MODE_TABLE) {
        /* Keep every step within complete cycles of the actual sample. */
        unsigned length=frames?frames:((unsigned)w->cycles<<w->log2_size)+w->first;
        unsigned size=1u<<w->log2_size;
        if(!k)ms_ui_cell(c,"START","frm",0,w->first,0,(int32_t)(length-size),MS_BAR_UNIPOLAR,length>size);
        else if(k==1)ms_ui_cell(c,"SIZE","pow2",0,w->log2_size,4,ms_edit_table_bits(length-w->first),MS_BAR_SELECTOR,ms_edit_table_bits(length-w->first)>4);
        else if(k==2)ms_ui_cell(c,"CYCLES","",0,w->cycles,1,ms_edit_cycles(length-w->first,w->log2_size),MS_BAR_SELECTOR,ms_edit_cycles(length-w->first,w->log2_size)>1);
        else ms_ui_cell(c,"SCAN","%",0,w->scan,0,32768,MS_BAR_UNIPOLAR,w->cycles>1);
    } else {
        const ms_grain_control *q=&ms_grain_controls[page-1][k];int32_t v=ms_grain_get(&r->grain[target],page-1,k);
        const char *name=page==2&&k==3?(v?"SOFT":"TRI"):0;
        ms_edit_param(c,q,name,page==1&&k==0?"pow2":name?"":"%",v,q->min,q->max);
    }
    return 1;
}
static int ms_edit_turn(ms_pool *p,unsigned t,unsigned target,unsigned page,unsigned k,int32_t delta,const ms_control_cell *c)
{
    ms_recipe r=p->part[t].recipe;
    int32_t step=c->kind==MS_BAR_SELECTOR?1:c->unit[0]=='%'?328:1;
    if(target==MS_EDIT_PATCH&&page==2&&k==3)return 0;
    int32_t x=ms_ui_limit(c->value+ms_ui_limit(delta,-32,32)*step,c->min,c->max);
    if(target==MS_EDIT_PATCH) {
        if(!page) {
            if(!k&&x!=MS_FILTER_OFF&&r.filter.mode==MS_FILTER_OFF&&!r.filter.cutoff&&!r.filter.resonance&&!r.filter.drive)r.filter.cutoff=24576;
            if(!ms_filter_set(&r.filter,k,x))return 0;
        } else {
            if((page==1||k<2)&&r.interaction!=MS_PAIRS) {
                ms_pair_default(&r);for(unsigned i=0;i<2;++i)r.pair[i].amount=32768;
            }
            if(!ms_pair_set(&r,page-1,k,x))return 0;
        }
    } else {
        ms_osc_recipe *o=&r.osc[target];ms_wave *w=&r.wave[target];
        unsigned frames=ms_edit_frames(p,&r,target);
        if(!page) {
            if(!k) {
                if(x==MS_MODE_TABLE&&frames<16)x=delta>0?MS_MODE_GRAIN:MS_MODE_PCM;
                if(x==w->mode)return 0;
                w->mode=(uint8_t)x;
                if(x==MS_MODE_TABLE)ms_edit_fit_table(&r,target,frames);
                if(x==MS_MODE_GRAIN&&r.grain[target].log2_size<6)ms_grain_default(&r.grain[target]);
            } else if(k==1)o->gain=(uint16_t)x;
            else {
                int cents=ms_edit_cents(o->rate_q16),coarse=ms_edit_coarse(cents);
                o->rate_q16=ms_edit_pitch(k==2?x*100+cents-coarse*100:coarse*100+x);
            }
        } else if(w->mode==MS_MODE_PCM) {
            if(!ms_pcm_edit_set(&r.pcm[target],k,x))return 0;
        } else if(w->mode==MS_MODE_TABLE) {
            if(!k)w->first=(uint32_t)x;
            else if(k==1)w->log2_size=(uint8_t)x;
            else if(k==2)w->cycles=(uint16_t)x;
            else w->scan=(uint16_t)x;
            ms_edit_fit_table(&r,target,frames);
        } else if(!ms_grain_set(&r.grain[target],page-1,k,x))return 0;
    }
    return ms_pool_edit_patch(p,t,&r);
}
int ms_control_get(const ms_pool *p,unsigned t,unsigned s,unsigned page,unsigned route,unsigned k,ms_control_cell *c)
{
    if(!p||!p->bank||t>=4||k>=4||!c)return 0;
    if(s==MS_UI_EDIT)return ms_edit_get(p,t,route,page,k,c);
    if(page>=ms_control_count(s)||route>=16)return 0;
    const ms_part *a=&p->part[t];const ms_recipe *r=&a->recipe;
    ms_ui_cell(c,"","",0,0,0,0,MS_BAR_TEXT,0);
    if(s==MS_UI_SEL) {
        if(!page) {const ms_osc_recipe *o=&r->osc[k];ms_ui_cell(c,ms_ui_units[k],o->enabled?(a->plan.mismatch_mask&(1u<<k)?"MISMATCH":a->plan.missing_mask&(1u<<k)?"MISSING":r->wave[k].mode<3?ms_ui_types[r->wave[k].mode]:""):"",o->enabled?0:"OFF",o->enabled?o->slot+1:0,0,64,MS_BAR_SELECTOR,1);}
        else if(!k)ms_ui_cell(c,"MODE","",a->direct_slot<64?"DIRECT":"SYNTH",a->direct_slot<64,0,1,MS_BAR_SELECTOR,1);
        else if(k==1)ms_ui_cell(c,"SAMPLE",a->direct_choice<64&&!ms_ui_slot(p->bank,a->direct_choice)?"MISSING":"",a->direct_choice<64?0:"NONE",a->direct_choice<64?a->direct_choice+1:0,0,64,MS_BAR_SELECTOR,a->direct_slot<64);
    } else if(s==MS_UI_ENV) {
        if(!page) {static const char *const names[]={"ATTACK","DECAY","SUSTAIN","RELEASE"};
            int32_t x=k==0?a->adsr.attack_ms:k==1?a->adsr.decay_ms:k==2?a->adsr.sustain:a->adsr.release_ms;
            ms_ui_cell(c,names[k],k==2?"%":"ms",0,x,0,k==2?32768:10000,MS_BAR_UNIPOLAR,1);}
        else ms_ui_cell(c,ms_env_controls[k].label,k==3?"%":"ms",0,ms_env_get(&r->env[page-1],k),0,k==3?32768:10000,MS_BAR_UNIPOLAR,1);
    } else if(s==MS_UI_LFO) {
        if(page<2) {unsigned i=page*2+k/2;const ms_lfo *l=&r->lfo[i];
            static const char *const shape[]={"LFO 1 SHAPE","LFO 2 SHAPE","LFO 3 SHAPE","LFO 4 SHAPE"};
            static const char *const rate[]={"LFO 1 RATE","LFO 2 RATE","LFO 3 RATE","LFO 4 RATE"};
            if(!(k&1))ms_ui_cell(c,shape[i],"",ms_ui_shapes[l->shape<=2?l->shape:0],l->shape,0,2,MS_BAR_SELECTOR,1);
            else ms_ui_cell(c,rate[i],"Hz",l->increment?0:"0.00",(int32_t)ms_ui_rate_pos(l->increment),0,100,MS_BAR_UNIPOLAR,1);}
        else {ms_route m=ms_ui_route(r,route);unsigned on=m.source<MS_SOURCES,d=m.target<=MS_MOD_PAIR_LEVEL?m.target:0;
            if(!k)ms_ui_cell(c,"SOURCE","",on?ms_ui_src[m.source]:"OFF",on?m.source+1:0,0,MS_SOURCES,MS_BAR_SELECTOR,1);
            else if(k==1)ms_ui_cell(c,"DEST","",on?ms_ui_dst[d]:"-",d,0,MS_MOD_PAIR_LEVEL,MS_BAR_SELECTOR,on);
            else if(k==2)ms_ui_cell(c,"UNIT","",!on?"-":d>=MS_MOD_PAIR_AMOUNT?(m.osc?"PAIR B":"PAIR A"):d>=MS_MOD_CUTOFF?"FILTER":d==MS_MOD_FOLD?"PATCH":ms_ui_units[m.osc<4?m.osc:0],m.osc,0,3,MS_BAR_SELECTOR,on&&ms_ui_units_count(r,d)>1);
            else ms_ui_cell(c,"AMOUNT","%",0,on?m.amount:0,-32768,32767,MS_BAR_BIPOLAR,on);}
    } else if(s==MS_UI_HOME) {
        if(page){
            static const char *const osc[]={"OSC 1","OSC 2","OSC 3","OSC 4"};
            unsigned active=r->osc[k].enabled&&a->direct_slot>=MS_SAMPLE_SLOTS;
            ms_ui_cell(c,osc[k],"%",active?0:r->osc[k].enabled?"DIRECT":"OFF",r->osc[k].gain,0,32768,MS_BAR_UNIPOLAR,active);
            return 1;
        }
        static const char *const name[]={"LEVEL","CUTOFF","ATTACK","RELEASE"};
        int32_t x=k==0?a->live.level:k==1?a->live.cutoff:k==2?a->adsr.attack_ms:a->adsr.release_ms;
        ms_ui_cell(c,name[k],k<2?"%":"ms",0,x,0,k<2?32768:10000,MS_BAR_UNIPOLAR,1);
    }
    return 1;
}
/* A selector's position is its rank among reachable choices. Keep this
 * entirely separate from the displayed value and stored enum/sample ID. */
static int32_t ms_ui_rank(const uint8_t *choices,unsigned count,unsigned value)
{
    if(count<2)return -1; /* fixed/unavailable: no misleading position bar */
    for(unsigned i=0;i<count;++i)
        if(choices[i]==value)return (int32_t)((i*1000u+(count-1)/2)/(count-1));
    return -1; /* e.g. a saved reference which is no longer selectable */
}
int32_t ms_control_ratio(const ms_pool *p,unsigned t,unsigned s,unsigned page,unsigned route,unsigned k)
{
    ms_control_cell c;
    if(!ms_control_get(p,t,s,page,route,k,&c)||!c.active)return -1;
    if(c.kind==MS_BAR_BIPOLAR&&c.value==0)return 500;
    const ms_part *a=&p->part[t];const ms_recipe *r=&a->recipe;
    uint8_t choices[MS_SAMPLE_SLOTS+1];unsigned count=0,value=0;
    if(s==MS_UI_EDIT&&route<MS_EDIT_PATCH&&!page&&!k&&ms_edit_frames(p,r,route)<16) {
        choices[count++]=MS_MODE_PCM;choices[count++]=MS_MODE_GRAIN;
        return ms_ui_rank(choices,count,r->wave[route].mode);
    }
    if(s==MS_UI_SEL&&(!page||k==1)) {
        /* OFF is a choice for PATCH oscillators, never for DIRECT. */
        if(!page)choices[count++]=MS_NONE;
        value=!page?(r->osc[k].enabled?r->osc[k].slot:MS_NONE):a->direct_choice;
        for(unsigned i=0;i<MS_SAMPLE_SLOTS;++i)
            if(ms_ui_slot(p->bank,i)||i==value)choices[count++]=(uint8_t)i;
        return ms_ui_rank(choices,count,value);
    }
    if(s==MS_UI_LFO&&page==2&&k<3) {
        ms_route m=ms_ui_route(r,route);
        if(!k) {
            for(unsigned i=0;i<sizeof ms_ui_source_order;++i) {
                unsigned v=ms_ui_source_order[i];
                if(v==MS_ROUTE_OFF||ms_ui_source_ok(r,v))choices[count++]=(uint8_t)v;
            }
            value=m.source;
        } else if(k==1) {
            for(unsigned i=0;i<=MS_MOD_PAIR_LEVEL;++i)
                if(ms_ui_first_unit(r,i)!=MS_NONE)choices[count++]=(uint8_t)i;
            value=m.target;
        } else {
            for(unsigned i=0;i<ms_ui_units_count(r,m.target);++i)
                if(ms_ui_unit_ok(r,m.target,i))choices[count++]=(uint8_t)i;
            value=m.osc;
        }
        return ms_ui_rank(choices,count,value);
    }
    if(c.max<=c.min)return -1;
    return ms_ui_limit((c.value-c.min)*1000/(c.max-c.min),0,1000);
}
static int ms_macro_live_recipe(ms_pool *,unsigned,const ms_recipe *);
int ms_control_turn(ms_pool *p,unsigned t,unsigned s,unsigned page,unsigned route,unsigned k,int32_t delta)
{
    ms_control_cell c;if(!delta||!ms_control_get(p,t,s,page,route,k,&c)||!c.active)return 0;
    if(s==MS_UI_EDIT)return ms_edit_turn(p,t,route,page,k,delta,&c);
    ms_part *a=&p->part[t];ms_recipe r=a->recipe;int dir=delta>0?1:-1;
    int32_t step=c.max>1000?(c.unit[0]=='m'?10:328):1;
    int32_t x=ms_ui_limit(c.value+ms_ui_limit(delta,-32,32)*step,c.min,c.max);
    if(s==MS_UI_SEL) {
        if(!page) {
            ms_osc_recipe *o=&r.osc[k];unsigned old=o->enabled?o->slot:MS_NONE;
            unsigned next=ms_ui_next_slot(p->bank,old,dir,1);if(next==old)return 0;
            if(next==MS_NONE)o->enabled=0;
            else {o->enabled=1;o->slot=(uint8_t)next;if(!o->rate_q16){o->gain=8192;o->rate_q16=65536;}
                /* Preserve TABLE geometry; suspend incompatible sources. */}
        } else if(!k) {
            if(dir<0){if(a->direct_slot>=64)return 0;if(!a->configured){ms_recipe empty={0};return ms_pool_patch(p,t,&empty,0);}return ms_pool_select_synth(p,t);}
            if(a->direct_slot<64)return 0;
            unsigned next=a->direct_choice<64?a->direct_choice:ms_ui_next_slot(p->bank,MS_NONE,1,0);
            return ms_pool_select_direct(p,t,next);
        } else {unsigned next=ms_ui_next_slot(p->bank,a->direct_choice,dir,0);return next!=a->direct_choice&&ms_pool_select_direct(p,t,next);}
    } else if(s==MS_UI_ENV&&!page) {
        if(!a->adsr.enabled){ms_adsr_default(&a->adsr);ms_pool_stop_track(p,t);}
        if(!k)a->adsr.attack_ms=(uint16_t)x;else if(k==1)a->adsr.decay_ms=(uint16_t)x;else if(k==2)a->adsr.sustain=(uint16_t)x;else a->adsr.release_ms=(uint16_t)x;
        return 1;
    } else if(s==MS_UI_HOME) {
        if(page){if(x==r.osc[k].gain)return 0;r.osc[k].gain=(uint16_t)x;return ms_macro_live_recipe(p,t,&r);}
        if(!k)a->live.level=(uint16_t)x;else if(k==1)a->live.cutoff=(uint16_t)x;else {if(!a->adsr.enabled){ms_adsr_default(&a->adsr);ms_pool_stop_track(p,t);}if(k==2)a->adsr.attack_ms=(uint16_t)x;else a->adsr.release_ms=(uint16_t)x;}return 1;
    } else if(s==MS_UI_ENV) {if(!ms_env_set(&r.env[page-1],k,x))return 0;}
    else if(s==MS_UI_LFO) {
        if(page<2) {ms_lfo *l=&r.lfo[page*2+k/2];if(k&1)l->increment=ms_ui_rates[!l->increment&&dir>0?0:x];else l->shape=(uint8_t)x;}
        else {ms_route m=ms_ui_route(&r,route);
            if(!k) {
                /* UI order OFF, LFO1..4, ENV1..4, OSC1..4. */
                const uint8_t *order=ms_ui_source_order;
                int i=0;while(i<12&&order[i]!=m.source)++i;
                int j=i+dir;while(j>=0&&j<=12&&order[j]!=MS_ROUTE_OFF&&!ms_ui_source_ok(&r,order[j]))j+=dir;
                if(j<0||j>12)return 0;
                m.source=order[j];if(m.source==MS_ROUTE_OFF)m.amount=0;
                else if(!ms_ui_unit_ok(&r,m.target,m.osc)){m.target=MS_MOD_FOLD;m.osc=0;}
            } else if(k==1) {
                int j=(int)m.target+dir;while(j>=0&&j<=MS_MOD_PAIR_LEVEL&&ms_ui_first_unit(&r,(unsigned)j)==MS_NONE)j+=dir;
                if(j<0||j>MS_MOD_PAIR_LEVEL)return 0;
                m.target=(uint8_t)j;m.osc=(uint8_t)ms_ui_first_unit(&r,(unsigned)j);
            } else if(k==2) {
                int j=(int)m.osc+dir;while(j>=0&&j<(int)ms_ui_units_count(&r,m.target)&&!ms_ui_unit_ok(&r,m.target,(unsigned)j))j+=dir;
                if(j<0||j>=(int)ms_ui_units_count(&r,m.target))return 0;
                m.osc=(uint8_t)j;
            } else m.amount=(int16_t)x;
            ms_ui_store_route(&r,route,m);
        }
    } else return 0;
    return ms_pool_edit_patch(p,t,&r);
}

/* Recompile only the coefficients/graph controls supported by REC. Reader
 * count, sample descriptors, oscillator modes, TABLE geometry and grain
 * size never change. Retain phase, envelopes and note ownership. */
static int ms_macro_live_recipe(ms_pool *p,unsigned t,const ms_recipe *r)
{
    ms_part *a=&p->part[t];ms_plan plan;
    if(!ms_plan_compile(&plan,p->bank,r)||plan.count!=a->plan.count||plan.osc_mask!=a->plan.osc_mask)return 0;
    if(a->cache)return 0;
    unsigned cost=ms_plan_cost(&plan),used=ms_pool_cost(p);
    for(unsigned i=0;i<MS_NOTES;++i)if(p->note[i].active&&p->note[i].track==t&&!p->note[i].frozen){
        used=used-p->note[i].cost+cost;
        for(unsigned j=0;j<p->note[i].count;++j){
            unsigned k=plan.index[j];const ms_reader *rd=&p->reader[p->note[i].reader[j]];
            uint32_t old=a->recipe.osc[k].rate_q16;
            if(!old||((uint64_t)rd->pcm.step_q16*r->osc[k].rate_q16/old)>UINT32_MAX)return 0;
        }
    }
    if(p->cost_budget&&used>p->cost_budget)return 0;
    for(unsigned i=0;i<MS_NOTES;++i)if(p->note[i].active&&p->note[i].track==t&&!p->note[i].frozen){
        ms_note *n=&p->note[i];n->cost=(uint8_t)cost;n->interaction=r->interaction;
        for(unsigned j=0;j<n->count;++j){
            unsigned k=plan.index[j];ms_reader *rd=&p->reader[n->reader[j]];
            if(r->osc[k].rate_q16!=a->recipe.osc[k].rate_q16){
                uint64_t step=(uint64_t)rd->pcm.step_q16*r->osc[k].rate_q16/a->recipe.osc[k].rate_q16;
                rd->pcm.step_q16=step?(uint32_t)step:1u;
            }
            rd->gain=r->osc[k].gain;
        }
    }
    a->recipe=*r;a->plan=plan;return 1;
}
int ms_macro_control_get(const ms_pool *p,unsigned t,unsigned type,unsigned id,ms_control_cell *c)
{
    if(!p||t>=MS_TRACKS||!ms_macro_address_valid(type,id)||type>=MS_MC_TRACK_FX)return 0;
    unsigned page=id>>6,target=(id>>2)&15u,k=id&3u,section=MS_UI_EDIT;
    const ms_part *a=&p->part[t];const ms_recipe *r=&a->recipe;
    if(a->direct_slot<MS_SAMPLE_SLOTS&&type!=MS_MC_HOME&&!(type==MS_MC_ENV&&id<4))return 0;
    if(type==MS_MC_HOME){section=MS_UI_HOME;page=target=0;}
    else if(type==MS_MC_ENV){section=MS_UI_ENV;page=id/4;target=0;}
    else if(type==MS_MC_LFO){section=MS_UI_LFO;if(page<2)target=0;else if(target>=r->routes||r->route[target].source==MS_ROUTE_OFF)return 0;}
    else if(type==MS_MC_PATCH){target=MS_EDIT_PATCH;if((page==1||(page==2&&k<2))&&r->interaction!=MS_PAIRS)return 0;}
    else if(!r->osc[target].enabled||(type==MS_MC_TABLE&&r->wave[target].mode!=MS_MODE_TABLE)||
            (type==MS_MC_GRAIN&&r->wave[target].mode!=MS_MODE_GRAIN))return 0;
    if(!ms_control_get(p,t,section,page,target,k,c)||!c->active||c->max<=c->min)return 0;
    return 1;
}
int ms_macro_control_set(ms_pool *p,unsigned t,unsigned type,unsigned id,unsigned value)
{
    ms_control_cell c;if(value>127||!ms_macro_control_get(p,t,type,id,&c))return 0;
    int32_t x=c.min+((int32_t)value*(c.max-c.min)+63)/127;
    ms_part *a=&p->part[t];ms_recipe r=a->recipe;
    unsigned page=id>>6,target=(id>>2)&15u,k=id&3u;
    if(type==MS_MC_HOME|| (type==MS_MC_ENV&&id<4)){
        if(type==MS_MC_HOME&&k<2){if(!k)a->live.level=(uint16_t)x;else a->live.cutoff=(uint16_t)x;return 1;}
        if(!a->adsr.enabled)ms_adsr_default(&a->adsr);
        if(type==MS_MC_HOME){if(k==2)a->adsr.attack_ms=(uint16_t)x;else a->adsr.release_ms=(uint16_t)x;}
        else if(!k)a->adsr.attack_ms=(uint16_t)x;else if(k==1)a->adsr.decay_ms=(uint16_t)x;else if(k==2)a->adsr.sustain=(uint16_t)x;else a->adsr.release_ms=(uint16_t)x;
        return 1;
    }
    if(type==MS_MC_ENV){if(!ms_env_set(&r.env[id/4-1],k,x))return 0;}
    else if(type==MS_MC_LFO){
        if(page<2){ms_lfo *l=&r.lfo[page*2+k/2];if(k&1)l->increment=ms_ui_rates[x];else l->shape=(uint8_t)x;}
        else r.route[target].amount=(int16_t)x;
    }else if(type==MS_MC_OSC){
        ms_osc_recipe *o=&r.osc[target];if(k==1)o->gain=(uint16_t)x;
        else {int cents=ms_edit_cents(o->rate_q16),coarse=ms_edit_coarse(cents);o->rate_q16=ms_edit_pitch(k==2?x*100+cents-coarse*100:coarse*100+x);}
    }else if(type==MS_MC_TABLE)r.wave[target].scan=(uint16_t)x;
    else if(type==MS_MC_GRAIN){if(!ms_grain_set(&r.grain[target],page-1,k,x))return 0;}
    else if(type==MS_MC_PATCH){
        if(!page){if(!ms_filter_set(&r.filter,k,x))return 0;}
        else if(!ms_pair_set(&r,page-1,k,x))return 0;
    }else return 0;
    return ms_macro_live_recipe(p,t,&r);
}
