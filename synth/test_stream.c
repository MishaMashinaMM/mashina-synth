/* SPDX-License-Identifier: GPL-3.0-only */
#include "freeze_stream.h"
#include "freeze.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
enum { CAP=1024 };
typedef struct {
    int16_t wave[MS_TRACKS][CAP];
    ms_recipe recipe[MS_TRACKS];
    ms_render_record record[MS_TRACKS];
    unsigned stage[MS_TRACKS],valid[MS_TRACKS],pos[MS_TRACKS];
    unsigned calls,fail_save,fail_erase,fail_write,fail_commit,corrupt;
} mock;
static int save(void *ctx,unsigned t,const ms_recipe *r,const ms_live *l,const ms_render_spec *s)
{
    mock *m=ctx; (void)l; (void)s; ++m->calls;
    if(m->fail_save) return 0;
    m->recipe[t]=*r; m->stage[t]=1; return 1;
}
static int invalid(void *ctx,unsigned t)
{
    mock *m=ctx; ++m->calls; m->valid[t]=0; m->stage[t]=2; return 1;
}
static int erase(void *ctx,unsigned t)
{
    mock *m=ctx; assert(m->stage[t]==2&&!m->valid[t]); ++m->calls;
    if(m->fail_erase) return 0;
    memset(m->wave[t],255,sizeof m->wave[t]); m->pos[t]=0; m->stage[t]=3; return 1;
}
static int write_frames(void *ctx,unsigned t,uint32_t f,const int16_t *v,unsigned n)
{
    mock *m=ctx; assert(m->stage[t]==3&&!m->valid[t]&&f==m->pos[t]&&n<=128&&f+n<=CAP);
    ++m->calls; if(m->fail_write) return 0;
    for(unsigned i=0;i<n;++i) { assert((uint16_t)m->wave[t][f+i]==65535); m->wave[t][f+i]=v[i]; }
    m->pos[t]+=n; return 1;
}
static int read_frames(void *ctx,unsigned t,uint32_t f,int16_t *v,unsigned n)
{
    mock *m=ctx; assert(f+n<=m->pos[t]&&n<=128); ++m->calls;
    memcpy(v,&m->wave[t][f],n*2u);
    if(m->corrupt && m->pos[t]==CAP && f==0) v[0]^=1;
    return 1;
}
static const void *map(void *ctx,unsigned t) { mock *m=ctx; return m->wave[t]; }
static int commit(void *ctx,unsigned t,const ms_recipe *r,uint64_t gen,const ms_render_record *rec)
{
    mock *m=ctx; assert(m->stage[t]==3&&!m->valid[t]&&m->pos[t]==rec->frames&&gen);
    assert(m->recipe[t].fold==r->fold); ++m->calls;
    if(m->fail_commit) return 0;
    m->record[t]=*rec; m->valid[t]=1; m->stage[t]=4; return 1;
}
static int fits(void *ctx,unsigned t,uint32_t n) { (void)ctx; (void)t; return n<=CAP; }
static int reserve(void *ctx,unsigned t,uint32_t n) { mock *m=ctx; return m->stage[t]==2&&n<=CAP; }
static int run(ms_stream *s,ms_pool *p)
{
    int rc; do { rc=ms_stream_step(s,p); } while(!rc); return rc;
}
int main(void)
{
    static mock m;
    ms_stream_io io={&m,save,invalid,erase,write_frames,read_frames,map,commit,fits,reserve};
    static const int16_t a[]={12000,-8000,4000,-20000,1000,16000};
    ms_bank b={0}; b.generation=1; b.slot[0]=(ms_pcm_sample){a,6,0,6};
    ms_pool p; ms_stream s; ms_pool_init(&p,24,48); ms_stream_init(&s,&io);
    ms_stream_bank(&s,&p,&b);
    ms_recipe r={0}; r.osc[0]=(ms_osc_recipe){1,0,32768,98304}; r.fold=12000;
    r.routes=1; r.lfo[0]=(ms_lfo){1u<<25,MS_TRI}; r.route[0]=(ms_route){0,MS_MOD_GAIN,0,8000};
    ms_render_spec spec={CAP,177,233,1,0};
    for(unsigned t=0;t<MS_TRACKS;++t) {
        assert(ms_pool_patch(&p,t,&r,0));
        assert(ms_stream_begin(&s,&p,t,&spec,1) && run(&s,&p)==1);
        assert(m.valid[t]&&s.cache[t].valid&&p.part[t].cache==&s.cache[t]);
    }
    /* Stream matches full-buffer renderer, including crossfade spanning chunks. */
    ms_freeze_job j; ms_cache c; int16_t expected[CAP];
    assert(ms_freeze_begin(&j,&p.part[0].plan,expected,CAP,CAP,1,177,233));
    while(!ms_freeze_step(&j,77)) {}
    assert(ms_freeze_finish(&j,&c));
    assert(!memcmp(expected,m.wave[0],sizeof expected));
    assert(m.record[0].loop_start==410 && m.record[0].loop_end==CAP);
    for(unsigned t=0;t<4;++t) assert(ms_pool_note_on(&p,t,60,127,65536));
    unsigned calls=m.calls;
    assert(!ms_stream_begin(&s,&p,0,&spec,0)&&m.calls==calls&&ms_pool_notes(&p)==4);
    ms_render_spec huge={CAP+1,0,0,0,0};
    assert(!ms_stream_begin(&s,&p,0,&huge,1)&&m.calls==calls&&m.valid[0]);
    m.fail_save=1;
    assert(!ms_stream_begin(&s,&p,0,&spec,1)&&m.valid[0]&&ms_pool_notes(&p)==4);
    m.fail_save=0;
    assert(ms_stream_begin(&s,&p,0,&spec,1)&&!m.valid[0]&&!s.cache[0].valid);
    assert(m.pos[0]==0&&m.stage[0]==3&&ms_pool_notes(&p)==3);
    assert(!ms_pool_note_on(&p,0,60,127,65536));
    assert(ms_stream_step(&s,&p)==0&&m.pos[0]==128);
    ms_stream_cancel(&s,&p); assert(!m.valid[0]&&p.part[0].enabled&&m.valid[1]);
    m.fail_erase=1;
    assert(!ms_stream_begin(&s,&p,0,&spec,1)&&!m.valid[0]&&p.part[0].enabled);
    m.fail_erase=0; m.fail_write=1;
    assert(ms_stream_begin(&s,&p,0,&spec,1)&&run(&s,&p)==-1&&!m.valid[0]);
    m.fail_write=0; m.corrupt=1;
    assert(ms_stream_begin(&s,&p,0,&spec,1)&&run(&s,&p)==-1&&!m.valid[0]);
    m.corrupt=0; m.fail_commit=1;
    assert(ms_stream_begin(&s,&p,0,&spec,1)&&run(&s,&p)==-1&&!m.valid[0]);
    m.fail_commit=0;
    assert(ms_stream_begin(&s,&p,0,&spec,1)&&run(&s,&p)==1&&m.valid[0]);
    assert(ms_stream_begin(&s,&p,0,&spec,1));
    ms_stream_bank(&s,&p,0); ++b.generation; ms_stream_bank(&s,&p,&b);
    assert(ms_stream_step(&s,&p)==-1&&!s.cache[0].valid&&!p.part[0].cache);
    assert(m.recipe[0].fold==r.fold);
    static const int16_t dc[]={12000,12000,12000,12000};
    static const int16_t hi[]={20000,0,-20000,0};
    static const int16_t ny[]={20000,-20000};
    ms_pool_bank(&p,0);b.slot[0]=(ms_pcm_sample){dc,4,0,4};++b.generation;ms_stream_bank(&s,&p,&b);
    r=(ms_recipe){0};r.osc[0]=(ms_osc_recipe){1,0,32768,65536};
    assert(ms_pool_patch(&p,0,&r,0));
    spec=(ms_render_spec){256,64,32,1,11025};
    assert(ms_stream_begin(&s,&p,0,&spec,1)&&run(&s,&p)==1);
    assert(m.record[0].sample_rate==11025&&m.record[0].frames==256&&m.record[0].loop_start==96);
    for(unsigned i=40;i<256;++i)assert(m.wave[0][i]==12000);
    assert(s.cache[0].sample_rate==11025);
    ms_voice v;assert(ms_voice_start_frozen(&v,&p.part[0].plan,&s.cache[0],65536,32768)&&v.osc[0].step_q16==16384);
    ms_pool_bank(&p,0);b.slot[0]=(ms_pcm_sample){hi,4,0,4};++b.generation;ms_stream_bank(&s,&p,&b);
    spec=(ms_render_spec){256,0,0,0,11025};
    assert(ms_stream_begin(&s,&p,0,&spec,1)&&run(&s,&p)==1);
    for(unsigned i=16;i<256;++i)assert(m.wave[0][i]>=-40&&m.wave[0][i]<=40);
    ms_pool_bank(&p,0);b.slot[0]=(ms_pcm_sample){ny,2,0,2};++b.generation;ms_stream_bank(&s,&p,&b);
    spec=(ms_render_spec){512,0,0,0,22050};
    assert(ms_stream_begin(&s,&p,0,&spec,1)&&run(&s,&p)==1);
    for(unsigned i=32;i<512;++i)assert(m.wave[0][i]>=-40&&m.wave[0][i]<=40);
    spec.sample_rate=16000;calls=m.calls;
    assert(!ms_stream_begin(&s,&p,0,&spec,1)&&m.calls==calls);
    spec=(ms_render_spec){256,0,0,0,44100};
    assert(ms_pool_patch(&p,0,&r,0));assert(ms_pool_note_on(&p,0,60,127,65536));
    m.recipe[0]=r;m.fail_save=1;
    assert(ms_stream_begin_export(&s,&p,0,&spec,1));
    assert(p.part[0].enabled&&!p.part[0].cache&&ms_pool_track_notes(&p,0)==1);
    assert(run(&s,&p)==1&&m.valid[0]&&!p.part[0].cache&&ms_pool_track_notes(&p,0)==1);
    assert(ms_stream_begin_export(&s,&p,0,&spec,1));ms_stream_cancel(&s,&p);
    assert(!m.valid[0]&&p.part[0].enabled&&!p.part[0].cache&&ms_pool_track_notes(&p,0)==1);
    puts("Independent RENDER bypasses recipe save, preserves live source and cancel semantics");
    puts("Reduced-rate FREEZE: output geometry, sustained DC, anti-alias rejection and playback speed passed");
    puts("Single-slot destructive freeze: save-before-erase, streamed PCM, crossfade equality, CRC verification, failure injection and other-track isolation passed");
    return 0;
}
