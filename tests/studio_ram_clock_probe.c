#include <assert.h>
#include <stdio.h>
#include "../studio/ram_clock.h"
static sc_clock c;
static uint64_t frame,expected;
static unsigned attacks,offs,cycles;
static uint8_t held[128];
static unsigned bpm;
static void sink(void *ctx,unsigned pitch,unsigned vel){
    (void)ctx;
    if(vel){
        assert(!held[pitch]);held[pitch]=1;
        /* One note at each quarter. Actual onset is rounded upward to
         * a control-block boundary, independent of UI polling. */
        expected=((uint64_t)attacks*22050u*60u+bpm-1u)/bpm;
        assert(frame>=expected&&frame-expected<32u);
        attacks++;
    }else{assert(held[pitch]);held[pitch]=0;offs++;}
}
static void tempo(unsigned rate){
    sm_note n[4]={{0,480,60,100},{480,480,60,100},{960,480,60,100},{1440,480,60,100}};
    sm_track t={0};t.channel=1;bpm=rate;attacks=offs=0;
    for(unsigned i=0;i<128;i++)held[i]=0;
    assert(sc_prepare(&c,n,4,1,0,t,bpm)==SS_OK);
    for(frame=0;attacks<4001;frame+=32u)assert(sc_step(&c,32,sink,0)==SS_OK);
    assert(offs==4000&&attacks==4001&&held[60]);
    printf("%u BPM: 1000 loop boundaries, no accumulated drift, <= 32 samples error\n",bpm);
}
int main(void){
    tempo(20);tempo(120);tempo(137);tempo(300);
    puts("Audio-clock motif event order, tempo, and loop phase passed");return 0;
}
