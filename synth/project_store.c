/* SPDX-License-Identifier: GPL-3.0-only */
#include "project_store.h"
#define MP_MAGIC UINT32_C(0x3650534d) /* MSP6: per-track arpeggiator */
enum { MP_HEAD=32, MP_USED=386 };
enum { MP_RECORD=MS_PROJECT_BYTES+MS_PROJECT_META, MP_PAIR_BYTES=2*MP_RECORD };
_Static_assert(MP_HEAD+MP_PAIR_BYTES<=MS_FLASH_SECTOR,"two projects must fit one sector");
static uint32_t mp_get(const uint8_t *p,unsigned n)
{uint32_t v=0;for(unsigned i=0;i<n;++i)v|=(uint32_t)p[i]<<(8*i);return v;}
static void mp_put(uint8_t *p,uint32_t v,unsigned n)
{for(unsigned i=0;i<n;++i)p[i]=(uint8_t)(v>>(8*i));}
static int16_t mp_signed16(uint32_t v)
{return (int16_t)(v>=32768u?(int32_t)v-65536:(int32_t)v);}
static uint32_t mp_crc(uint32_t c,const uint8_t *p,unsigned n)
{while(n--){c^=*p++;for(unsigned i=0;i<8;++i)c=(c>>1)^(0xedb88320u&(0u-(c&1u)));}return c;}
static void mp_encode(uint8_t *b,const ms_project_track *t)
{
    for(unsigned i=0;i<MS_PROJECT_TRACK_BYTES;++i)b[i]=0;
    mp_put(b+0,(uint32_t)t->configured,1);
    mp_put(b+1,(uint32_t)t->direct_slot,1);
    mp_put(b+2,(uint32_t)t->enabled,1);
    mp_put(b+3,(uint32_t)t->channel,1);
    mp_put(b+4,(uint32_t)t->low,1);
    mp_put(b+5,(uint32_t)t->high,1);
    mp_put(b+6,(uint32_t)t->vlow,1);
    mp_put(b+7,(uint32_t)t->vhigh,1);
    mp_put(b+8,(uint32_t)t->direct_crc,4);
    mp_put(b+12,(uint32_t)t->volume,2);
    mp_put(b+14,(uint32_t)t->pan,2);
    mp_put(b+16,(uint32_t)t->live.level,2);
    mp_put(b+18,(uint32_t)t->live.cutoff,2);
    mp_put(b+20,(uint32_t)t->live.attack,2);
    mp_put(b+22,(uint32_t)t->live.release,2);
    mp_put(b+24,(uint32_t)t->recipe.interaction,1);
    mp_put(b+25,(uint32_t)t->recipe.routes,1);
    mp_put(b+26,(uint32_t)t->recipe.fold,2);
    mp_put(b+28,(uint32_t)t->recipe.osc[0].enabled,1);
    mp_put(b+29,(uint32_t)t->recipe.osc[0].slot,1);
    mp_put(b+30,(uint32_t)t->recipe.osc[0].gain,2);
    mp_put(b+32,(uint32_t)t->recipe.osc[0].rate_q16,4);
    mp_put(b+36,(uint32_t)t->recipe.osc[1].enabled,1);
    mp_put(b+37,(uint32_t)t->recipe.osc[1].slot,1);
    mp_put(b+38,(uint32_t)t->recipe.osc[1].gain,2);
    mp_put(b+40,(uint32_t)t->recipe.osc[1].rate_q16,4);
    mp_put(b+44,(uint32_t)t->recipe.osc[2].enabled,1);
    mp_put(b+45,(uint32_t)t->recipe.osc[2].slot,1);
    mp_put(b+46,(uint32_t)t->recipe.osc[2].gain,2);
    mp_put(b+48,(uint32_t)t->recipe.osc[2].rate_q16,4);
    mp_put(b+52,(uint32_t)t->recipe.osc[3].enabled,1);
    mp_put(b+53,(uint32_t)t->recipe.osc[3].slot,1);
    mp_put(b+54,(uint32_t)t->recipe.osc[3].gain,2);
    mp_put(b+56,(uint32_t)t->recipe.osc[3].rate_q16,4);
    mp_put(b+60,(uint32_t)t->recipe.lfo[0].increment,4);
    mp_put(b+64,(uint32_t)t->recipe.lfo[0].shape,1);
    mp_put(b+65,(uint32_t)t->recipe.lfo[1].increment,4);
    mp_put(b+69,(uint32_t)t->recipe.lfo[1].shape,1);
    mp_put(b+70,(uint32_t)t->recipe.lfo[2].increment,4);
    mp_put(b+74,(uint32_t)t->recipe.lfo[2].shape,1);
    mp_put(b+75,(uint32_t)t->recipe.lfo[3].increment,4);
    mp_put(b+79,(uint32_t)t->recipe.lfo[3].shape,1);
    mp_put(b+80,(uint32_t)t->recipe.route[0].source,1);
    mp_put(b+81,(uint32_t)t->recipe.route[0].target,1);
    mp_put(b+82,(uint32_t)t->recipe.route[0].osc,1);
    mp_put(b+83,(uint32_t)t->recipe.route[0].amount,2);
    mp_put(b+85,(uint32_t)t->recipe.route[1].source,1);
    mp_put(b+86,(uint32_t)t->recipe.route[1].target,1);
    mp_put(b+87,(uint32_t)t->recipe.route[1].osc,1);
    mp_put(b+88,(uint32_t)t->recipe.route[1].amount,2);
    mp_put(b+90,(uint32_t)t->recipe.route[2].source,1);
    mp_put(b+91,(uint32_t)t->recipe.route[2].target,1);
    mp_put(b+92,(uint32_t)t->recipe.route[2].osc,1);
    mp_put(b+93,(uint32_t)t->recipe.route[2].amount,2);
    mp_put(b+95,(uint32_t)t->recipe.route[3].source,1);
    mp_put(b+96,(uint32_t)t->recipe.route[3].target,1);
    mp_put(b+97,(uint32_t)t->recipe.route[3].osc,1);
    mp_put(b+98,(uint32_t)t->recipe.route[3].amount,2);
    mp_put(b+100,(uint32_t)t->recipe.route[4].source,1);
    mp_put(b+101,(uint32_t)t->recipe.route[4].target,1);
    mp_put(b+102,(uint32_t)t->recipe.route[4].osc,1);
    mp_put(b+103,(uint32_t)t->recipe.route[4].amount,2);
    mp_put(b+105,(uint32_t)t->recipe.route[5].source,1);
    mp_put(b+106,(uint32_t)t->recipe.route[5].target,1);
    mp_put(b+107,(uint32_t)t->recipe.route[5].osc,1);
    mp_put(b+108,(uint32_t)t->recipe.route[5].amount,2);
    mp_put(b+110,(uint32_t)t->recipe.route[6].source,1);
    mp_put(b+111,(uint32_t)t->recipe.route[6].target,1);
    mp_put(b+112,(uint32_t)t->recipe.route[6].osc,1);
    mp_put(b+113,(uint32_t)t->recipe.route[6].amount,2);
    mp_put(b+115,(uint32_t)t->recipe.route[7].source,1);
    mp_put(b+116,(uint32_t)t->recipe.route[7].target,1);
    mp_put(b+117,(uint32_t)t->recipe.route[7].osc,1);
    mp_put(b+118,(uint32_t)t->recipe.route[7].amount,2);
    mp_put(b+120,(uint32_t)t->recipe.route[8].source,1);
    mp_put(b+121,(uint32_t)t->recipe.route[8].target,1);
    mp_put(b+122,(uint32_t)t->recipe.route[8].osc,1);
    mp_put(b+123,(uint32_t)t->recipe.route[8].amount,2);
    mp_put(b+125,(uint32_t)t->recipe.route[9].source,1);
    mp_put(b+126,(uint32_t)t->recipe.route[9].target,1);
    mp_put(b+127,(uint32_t)t->recipe.route[9].osc,1);
    mp_put(b+128,(uint32_t)t->recipe.route[9].amount,2);
    mp_put(b+130,(uint32_t)t->recipe.route[10].source,1);
    mp_put(b+131,(uint32_t)t->recipe.route[10].target,1);
    mp_put(b+132,(uint32_t)t->recipe.route[10].osc,1);
    mp_put(b+133,(uint32_t)t->recipe.route[10].amount,2);
    mp_put(b+135,(uint32_t)t->recipe.route[11].source,1);
    mp_put(b+136,(uint32_t)t->recipe.route[11].target,1);
    mp_put(b+137,(uint32_t)t->recipe.route[11].osc,1);
    mp_put(b+138,(uint32_t)t->recipe.route[11].amount,2);
    mp_put(b+140,(uint32_t)t->recipe.route[12].source,1);
    mp_put(b+141,(uint32_t)t->recipe.route[12].target,1);
    mp_put(b+142,(uint32_t)t->recipe.route[12].osc,1);
    mp_put(b+143,(uint32_t)t->recipe.route[12].amount,2);
    mp_put(b+145,(uint32_t)t->recipe.route[13].source,1);
    mp_put(b+146,(uint32_t)t->recipe.route[13].target,1);
    mp_put(b+147,(uint32_t)t->recipe.route[13].osc,1);
    mp_put(b+148,(uint32_t)t->recipe.route[13].amount,2);
    mp_put(b+150,(uint32_t)t->recipe.route[14].source,1);
    mp_put(b+151,(uint32_t)t->recipe.route[14].target,1);
    mp_put(b+152,(uint32_t)t->recipe.route[14].osc,1);
    mp_put(b+153,(uint32_t)t->recipe.route[14].amount,2);
    mp_put(b+155,(uint32_t)t->recipe.route[15].source,1);
    mp_put(b+156,(uint32_t)t->recipe.route[15].target,1);
    mp_put(b+157,(uint32_t)t->recipe.route[15].osc,1);
    mp_put(b+158,(uint32_t)t->recipe.route[15].amount,2);
    mp_put(b+160,(uint32_t)t->recipe.wave[0].first,4);
    mp_put(b+164,(uint32_t)t->recipe.wave[0].cycles,2);
    mp_put(b+166,(uint32_t)t->recipe.wave[0].scan,2);
    mp_put(b+168,(uint32_t)t->recipe.wave[0].mode,1);
    mp_put(b+169,(uint32_t)t->recipe.wave[0].log2_size,1);
    mp_put(b+170,(uint32_t)t->recipe.wave[1].first,4);
    mp_put(b+174,(uint32_t)t->recipe.wave[1].cycles,2);
    mp_put(b+176,(uint32_t)t->recipe.wave[1].scan,2);
    mp_put(b+178,(uint32_t)t->recipe.wave[1].mode,1);
    mp_put(b+179,(uint32_t)t->recipe.wave[1].log2_size,1);
    mp_put(b+180,(uint32_t)t->recipe.wave[2].first,4);
    mp_put(b+184,(uint32_t)t->recipe.wave[2].cycles,2);
    mp_put(b+186,(uint32_t)t->recipe.wave[2].scan,2);
    mp_put(b+188,(uint32_t)t->recipe.wave[2].mode,1);
    mp_put(b+189,(uint32_t)t->recipe.wave[2].log2_size,1);
    mp_put(b+190,(uint32_t)t->recipe.wave[3].first,4);
    mp_put(b+194,(uint32_t)t->recipe.wave[3].cycles,2);
    mp_put(b+196,(uint32_t)t->recipe.wave[3].scan,2);
    mp_put(b+198,(uint32_t)t->recipe.wave[3].mode,1);
    mp_put(b+199,(uint32_t)t->recipe.wave[3].log2_size,1);
    mp_put(b+200,(uint32_t)t->recipe.grain[0].position,2);
    mp_put(b+202,(uint32_t)t->recipe.grain[0].spread,2);
    mp_put(b+204,(uint32_t)t->recipe.grain[0].density,2);
    mp_put(b+206,(uint32_t)t->recipe.grain[0].pitch_jitter,2);
    mp_put(b+208,(uint32_t)t->recipe.grain[0].reverse,2);
    mp_put(b+210,(uint32_t)t->recipe.grain[0].scan,2);
    mp_put(b+212,(uint32_t)t->recipe.grain[0].log2_size,1);
    mp_put(b+213,(uint32_t)t->recipe.grain[0].window,1);
    mp_put(b+214,(uint32_t)t->recipe.grain[1].position,2);
    mp_put(b+216,(uint32_t)t->recipe.grain[1].spread,2);
    mp_put(b+218,(uint32_t)t->recipe.grain[1].density,2);
    mp_put(b+220,(uint32_t)t->recipe.grain[1].pitch_jitter,2);
    mp_put(b+222,(uint32_t)t->recipe.grain[1].reverse,2);
    mp_put(b+224,(uint32_t)t->recipe.grain[1].scan,2);
    mp_put(b+226,(uint32_t)t->recipe.grain[1].log2_size,1);
    mp_put(b+227,(uint32_t)t->recipe.grain[1].window,1);
    mp_put(b+228,(uint32_t)t->recipe.grain[2].position,2);
    mp_put(b+230,(uint32_t)t->recipe.grain[2].spread,2);
    mp_put(b+232,(uint32_t)t->recipe.grain[2].density,2);
    mp_put(b+234,(uint32_t)t->recipe.grain[2].pitch_jitter,2);
    mp_put(b+236,(uint32_t)t->recipe.grain[2].reverse,2);
    mp_put(b+238,(uint32_t)t->recipe.grain[2].scan,2);
    mp_put(b+240,(uint32_t)t->recipe.grain[2].log2_size,1);
    mp_put(b+241,(uint32_t)t->recipe.grain[2].window,1);
    mp_put(b+242,(uint32_t)t->recipe.grain[3].position,2);
    mp_put(b+244,(uint32_t)t->recipe.grain[3].spread,2);
    mp_put(b+246,(uint32_t)t->recipe.grain[3].density,2);
    mp_put(b+248,(uint32_t)t->recipe.grain[3].pitch_jitter,2);
    mp_put(b+250,(uint32_t)t->recipe.grain[3].reverse,2);
    mp_put(b+252,(uint32_t)t->recipe.grain[3].scan,2);
    mp_put(b+254,(uint32_t)t->recipe.grain[3].log2_size,1);
    mp_put(b+255,(uint32_t)t->recipe.grain[3].window,1);
    mp_put(b+256,(uint32_t)t->recipe.env[0].attack,4);
    mp_put(b+260,(uint32_t)t->recipe.env[0].hold,4);
    mp_put(b+264,(uint32_t)t->recipe.env[0].decay,4);
    mp_put(b+268,(uint32_t)t->recipe.env[0].end,2);
    mp_put(b+270,(uint32_t)t->recipe.env[1].attack,4);
    mp_put(b+274,(uint32_t)t->recipe.env[1].hold,4);
    mp_put(b+278,(uint32_t)t->recipe.env[1].decay,4);
    mp_put(b+282,(uint32_t)t->recipe.env[1].end,2);
    mp_put(b+284,(uint32_t)t->recipe.env[2].attack,4);
    mp_put(b+288,(uint32_t)t->recipe.env[2].hold,4);
    mp_put(b+292,(uint32_t)t->recipe.env[2].decay,4);
    mp_put(b+296,(uint32_t)t->recipe.env[2].end,2);
    mp_put(b+298,(uint32_t)t->recipe.env[3].attack,4);
    mp_put(b+302,(uint32_t)t->recipe.env[3].hold,4);
    mp_put(b+306,(uint32_t)t->recipe.env[3].decay,4);
    mp_put(b+310,(uint32_t)t->recipe.env[3].end,2);
    mp_put(b+312,(uint32_t)t->recipe.pair[0].amount,2);
    mp_put(b+314,(uint32_t)t->recipe.pair[0].level,2);
    mp_put(b+316,(uint32_t)t->recipe.pair[0].mode,1);
    mp_put(b+317,(uint32_t)t->recipe.pair[1].amount,2);
    mp_put(b+319,(uint32_t)t->recipe.pair[1].level,2);
    mp_put(b+321,(uint32_t)t->recipe.pair[1].mode,1);
    mp_put(b+322,(uint32_t)t->recipe.pcm[0].start,2);
    mp_put(b+324,(uint32_t)t->recipe.pcm[0].end,2);
    mp_put(b+326,(uint32_t)t->recipe.pcm[0].loop,1);
    mp_put(b+327,(uint32_t)t->recipe.pcm[0].reverse,1);
    mp_put(b+328,(uint32_t)t->recipe.pcm[1].start,2);
    mp_put(b+330,(uint32_t)t->recipe.pcm[1].end,2);
    mp_put(b+332,(uint32_t)t->recipe.pcm[1].loop,1);
    mp_put(b+333,(uint32_t)t->recipe.pcm[1].reverse,1);
    mp_put(b+334,(uint32_t)t->recipe.pcm[2].start,2);
    mp_put(b+336,(uint32_t)t->recipe.pcm[2].end,2);
    mp_put(b+338,(uint32_t)t->recipe.pcm[2].loop,1);
    mp_put(b+339,(uint32_t)t->recipe.pcm[2].reverse,1);
    mp_put(b+340,(uint32_t)t->recipe.pcm[3].start,2);
    mp_put(b+342,(uint32_t)t->recipe.pcm[3].end,2);
    mp_put(b+344,(uint32_t)t->recipe.pcm[3].loop,1);
    mp_put(b+345,(uint32_t)t->recipe.pcm[3].reverse,1);
    mp_put(b+346,(uint32_t)t->recipe.filter.cutoff,2);
    mp_put(b+348,(uint32_t)t->recipe.filter.resonance,2);
    mp_put(b+350,(uint32_t)t->recipe.filter.drive,2);
    mp_put(b+352,(uint32_t)t->recipe.filter.mode,1);
    mp_put(b+353,t->adsr.attack_ms,2);mp_put(b+355,t->adsr.decay_ms,2);
    mp_put(b+357,t->adsr.sustain,2);mp_put(b+359,t->adsr.release_ms,2);
    b[361]=t->adsr.enabled;b[362]=t->direct_choice;
    b[363]=(uint8_t)t->transpose;b[364]=(uint8_t)t->fine;b[365]=t->delay;b[366]=t->velocity;b[367]=t->mixer_level;
    for(unsigned k=0;k<MS_PROJECT_FX;++k)b[368+k]=(uint8_t)t->fx[k];
    for(unsigned k=0;k<8;++k)b[378+k]=t->arp[k];
}
static int mp_decode(ms_project_track *t,const uint8_t *b)
{
    for(unsigned i=MP_USED;i<MS_PROJECT_TRACK_BYTES;++i)if(b[i])return 0;
    *t=(ms_project_track){0};
    t->configured=(uint8_t)mp_get(b+0,1);
    t->direct_slot=(uint8_t)mp_get(b+1,1);
    t->enabled=(uint8_t)mp_get(b+2,1);
    t->channel=(uint8_t)mp_get(b+3,1);
    t->low=(uint8_t)mp_get(b+4,1);
    t->high=(uint8_t)mp_get(b+5,1);
    t->vlow=(uint8_t)mp_get(b+6,1);
    t->vhigh=(uint8_t)mp_get(b+7,1);
    t->direct_crc=(uint32_t)mp_get(b+8,4);
    t->volume=(uint16_t)mp_get(b+12,2);
    t->pan=mp_signed16(mp_get(b+14,2));
    t->live.level=(uint16_t)mp_get(b+16,2);
    t->live.cutoff=(uint16_t)mp_get(b+18,2);
    t->live.attack=(uint16_t)mp_get(b+20,2);
    t->live.release=(uint16_t)mp_get(b+22,2);
    t->recipe.interaction=(uint8_t)mp_get(b+24,1);
    t->recipe.routes=(uint8_t)mp_get(b+25,1);
    t->recipe.fold=(uint16_t)mp_get(b+26,2);
    t->recipe.osc[0].enabled=(uint8_t)mp_get(b+28,1);
    t->recipe.osc[0].slot=(uint8_t)mp_get(b+29,1);
    t->recipe.osc[0].gain=(uint16_t)mp_get(b+30,2);
    t->recipe.osc[0].rate_q16=(uint32_t)mp_get(b+32,4);
    t->recipe.osc[1].enabled=(uint8_t)mp_get(b+36,1);
    t->recipe.osc[1].slot=(uint8_t)mp_get(b+37,1);
    t->recipe.osc[1].gain=(uint16_t)mp_get(b+38,2);
    t->recipe.osc[1].rate_q16=(uint32_t)mp_get(b+40,4);
    t->recipe.osc[2].enabled=(uint8_t)mp_get(b+44,1);
    t->recipe.osc[2].slot=(uint8_t)mp_get(b+45,1);
    t->recipe.osc[2].gain=(uint16_t)mp_get(b+46,2);
    t->recipe.osc[2].rate_q16=(uint32_t)mp_get(b+48,4);
    t->recipe.osc[3].enabled=(uint8_t)mp_get(b+52,1);
    t->recipe.osc[3].slot=(uint8_t)mp_get(b+53,1);
    t->recipe.osc[3].gain=(uint16_t)mp_get(b+54,2);
    t->recipe.osc[3].rate_q16=(uint32_t)mp_get(b+56,4);
    t->recipe.lfo[0].increment=(uint32_t)mp_get(b+60,4);
    t->recipe.lfo[0].shape=(uint8_t)mp_get(b+64,1);
    t->recipe.lfo[1].increment=(uint32_t)mp_get(b+65,4);
    t->recipe.lfo[1].shape=(uint8_t)mp_get(b+69,1);
    t->recipe.lfo[2].increment=(uint32_t)mp_get(b+70,4);
    t->recipe.lfo[2].shape=(uint8_t)mp_get(b+74,1);
    t->recipe.lfo[3].increment=(uint32_t)mp_get(b+75,4);
    t->recipe.lfo[3].shape=(uint8_t)mp_get(b+79,1);
    t->recipe.route[0].source=(uint8_t)mp_get(b+80,1);
    t->recipe.route[0].target=(uint8_t)mp_get(b+81,1);
    t->recipe.route[0].osc=(uint8_t)mp_get(b+82,1);
    t->recipe.route[0].amount=mp_signed16(mp_get(b+83,2));
    t->recipe.route[1].source=(uint8_t)mp_get(b+85,1);
    t->recipe.route[1].target=(uint8_t)mp_get(b+86,1);
    t->recipe.route[1].osc=(uint8_t)mp_get(b+87,1);
    t->recipe.route[1].amount=mp_signed16(mp_get(b+88,2));
    t->recipe.route[2].source=(uint8_t)mp_get(b+90,1);
    t->recipe.route[2].target=(uint8_t)mp_get(b+91,1);
    t->recipe.route[2].osc=(uint8_t)mp_get(b+92,1);
    t->recipe.route[2].amount=mp_signed16(mp_get(b+93,2));
    t->recipe.route[3].source=(uint8_t)mp_get(b+95,1);
    t->recipe.route[3].target=(uint8_t)mp_get(b+96,1);
    t->recipe.route[3].osc=(uint8_t)mp_get(b+97,1);
    t->recipe.route[3].amount=mp_signed16(mp_get(b+98,2));
    t->recipe.route[4].source=(uint8_t)mp_get(b+100,1);
    t->recipe.route[4].target=(uint8_t)mp_get(b+101,1);
    t->recipe.route[4].osc=(uint8_t)mp_get(b+102,1);
    t->recipe.route[4].amount=mp_signed16(mp_get(b+103,2));
    t->recipe.route[5].source=(uint8_t)mp_get(b+105,1);
    t->recipe.route[5].target=(uint8_t)mp_get(b+106,1);
    t->recipe.route[5].osc=(uint8_t)mp_get(b+107,1);
    t->recipe.route[5].amount=mp_signed16(mp_get(b+108,2));
    t->recipe.route[6].source=(uint8_t)mp_get(b+110,1);
    t->recipe.route[6].target=(uint8_t)mp_get(b+111,1);
    t->recipe.route[6].osc=(uint8_t)mp_get(b+112,1);
    t->recipe.route[6].amount=mp_signed16(mp_get(b+113,2));
    t->recipe.route[7].source=(uint8_t)mp_get(b+115,1);
    t->recipe.route[7].target=(uint8_t)mp_get(b+116,1);
    t->recipe.route[7].osc=(uint8_t)mp_get(b+117,1);
    t->recipe.route[7].amount=mp_signed16(mp_get(b+118,2));
    t->recipe.route[8].source=(uint8_t)mp_get(b+120,1);
    t->recipe.route[8].target=(uint8_t)mp_get(b+121,1);
    t->recipe.route[8].osc=(uint8_t)mp_get(b+122,1);
    t->recipe.route[8].amount=mp_signed16(mp_get(b+123,2));
    t->recipe.route[9].source=(uint8_t)mp_get(b+125,1);
    t->recipe.route[9].target=(uint8_t)mp_get(b+126,1);
    t->recipe.route[9].osc=(uint8_t)mp_get(b+127,1);
    t->recipe.route[9].amount=mp_signed16(mp_get(b+128,2));
    t->recipe.route[10].source=(uint8_t)mp_get(b+130,1);
    t->recipe.route[10].target=(uint8_t)mp_get(b+131,1);
    t->recipe.route[10].osc=(uint8_t)mp_get(b+132,1);
    t->recipe.route[10].amount=mp_signed16(mp_get(b+133,2));
    t->recipe.route[11].source=(uint8_t)mp_get(b+135,1);
    t->recipe.route[11].target=(uint8_t)mp_get(b+136,1);
    t->recipe.route[11].osc=(uint8_t)mp_get(b+137,1);
    t->recipe.route[11].amount=mp_signed16(mp_get(b+138,2));
    t->recipe.route[12].source=(uint8_t)mp_get(b+140,1);
    t->recipe.route[12].target=(uint8_t)mp_get(b+141,1);
    t->recipe.route[12].osc=(uint8_t)mp_get(b+142,1);
    t->recipe.route[12].amount=mp_signed16(mp_get(b+143,2));
    t->recipe.route[13].source=(uint8_t)mp_get(b+145,1);
    t->recipe.route[13].target=(uint8_t)mp_get(b+146,1);
    t->recipe.route[13].osc=(uint8_t)mp_get(b+147,1);
    t->recipe.route[13].amount=mp_signed16(mp_get(b+148,2));
    t->recipe.route[14].source=(uint8_t)mp_get(b+150,1);
    t->recipe.route[14].target=(uint8_t)mp_get(b+151,1);
    t->recipe.route[14].osc=(uint8_t)mp_get(b+152,1);
    t->recipe.route[14].amount=mp_signed16(mp_get(b+153,2));
    t->recipe.route[15].source=(uint8_t)mp_get(b+155,1);
    t->recipe.route[15].target=(uint8_t)mp_get(b+156,1);
    t->recipe.route[15].osc=(uint8_t)mp_get(b+157,1);
    t->recipe.route[15].amount=mp_signed16(mp_get(b+158,2));
    t->recipe.wave[0].first=(uint32_t)mp_get(b+160,4);
    t->recipe.wave[0].cycles=(uint16_t)mp_get(b+164,2);
    t->recipe.wave[0].scan=(uint16_t)mp_get(b+166,2);
    t->recipe.wave[0].mode=(uint8_t)mp_get(b+168,1);
    t->recipe.wave[0].log2_size=(uint8_t)mp_get(b+169,1);
    t->recipe.wave[1].first=(uint32_t)mp_get(b+170,4);
    t->recipe.wave[1].cycles=(uint16_t)mp_get(b+174,2);
    t->recipe.wave[1].scan=(uint16_t)mp_get(b+176,2);
    t->recipe.wave[1].mode=(uint8_t)mp_get(b+178,1);
    t->recipe.wave[1].log2_size=(uint8_t)mp_get(b+179,1);
    t->recipe.wave[2].first=(uint32_t)mp_get(b+180,4);
    t->recipe.wave[2].cycles=(uint16_t)mp_get(b+184,2);
    t->recipe.wave[2].scan=(uint16_t)mp_get(b+186,2);
    t->recipe.wave[2].mode=(uint8_t)mp_get(b+188,1);
    t->recipe.wave[2].log2_size=(uint8_t)mp_get(b+189,1);
    t->recipe.wave[3].first=(uint32_t)mp_get(b+190,4);
    t->recipe.wave[3].cycles=(uint16_t)mp_get(b+194,2);
    t->recipe.wave[3].scan=(uint16_t)mp_get(b+196,2);
    t->recipe.wave[3].mode=(uint8_t)mp_get(b+198,1);
    t->recipe.wave[3].log2_size=(uint8_t)mp_get(b+199,1);
    t->recipe.grain[0].position=(uint16_t)mp_get(b+200,2);
    t->recipe.grain[0].spread=(uint16_t)mp_get(b+202,2);
    t->recipe.grain[0].density=(uint16_t)mp_get(b+204,2);
    t->recipe.grain[0].pitch_jitter=(uint16_t)mp_get(b+206,2);
    t->recipe.grain[0].reverse=(uint16_t)mp_get(b+208,2);
    t->recipe.grain[0].scan=mp_signed16(mp_get(b+210,2));
    t->recipe.grain[0].log2_size=(uint8_t)mp_get(b+212,1);
    t->recipe.grain[0].window=(uint8_t)mp_get(b+213,1);
    t->recipe.grain[1].position=(uint16_t)mp_get(b+214,2);
    t->recipe.grain[1].spread=(uint16_t)mp_get(b+216,2);
    t->recipe.grain[1].density=(uint16_t)mp_get(b+218,2);
    t->recipe.grain[1].pitch_jitter=(uint16_t)mp_get(b+220,2);
    t->recipe.grain[1].reverse=(uint16_t)mp_get(b+222,2);
    t->recipe.grain[1].scan=mp_signed16(mp_get(b+224,2));
    t->recipe.grain[1].log2_size=(uint8_t)mp_get(b+226,1);
    t->recipe.grain[1].window=(uint8_t)mp_get(b+227,1);
    t->recipe.grain[2].position=(uint16_t)mp_get(b+228,2);
    t->recipe.grain[2].spread=(uint16_t)mp_get(b+230,2);
    t->recipe.grain[2].density=(uint16_t)mp_get(b+232,2);
    t->recipe.grain[2].pitch_jitter=(uint16_t)mp_get(b+234,2);
    t->recipe.grain[2].reverse=(uint16_t)mp_get(b+236,2);
    t->recipe.grain[2].scan=mp_signed16(mp_get(b+238,2));
    t->recipe.grain[2].log2_size=(uint8_t)mp_get(b+240,1);
    t->recipe.grain[2].window=(uint8_t)mp_get(b+241,1);
    t->recipe.grain[3].position=(uint16_t)mp_get(b+242,2);
    t->recipe.grain[3].spread=(uint16_t)mp_get(b+244,2);
    t->recipe.grain[3].density=(uint16_t)mp_get(b+246,2);
    t->recipe.grain[3].pitch_jitter=(uint16_t)mp_get(b+248,2);
    t->recipe.grain[3].reverse=(uint16_t)mp_get(b+250,2);
    t->recipe.grain[3].scan=mp_signed16(mp_get(b+252,2));
    t->recipe.grain[3].log2_size=(uint8_t)mp_get(b+254,1);
    t->recipe.grain[3].window=(uint8_t)mp_get(b+255,1);
    t->recipe.env[0].attack=(uint32_t)mp_get(b+256,4);
    t->recipe.env[0].hold=(uint32_t)mp_get(b+260,4);
    t->recipe.env[0].decay=(uint32_t)mp_get(b+264,4);
    t->recipe.env[0].end=(uint16_t)mp_get(b+268,2);
    t->recipe.env[1].attack=(uint32_t)mp_get(b+270,4);
    t->recipe.env[1].hold=(uint32_t)mp_get(b+274,4);
    t->recipe.env[1].decay=(uint32_t)mp_get(b+278,4);
    t->recipe.env[1].end=(uint16_t)mp_get(b+282,2);
    t->recipe.env[2].attack=(uint32_t)mp_get(b+284,4);
    t->recipe.env[2].hold=(uint32_t)mp_get(b+288,4);
    t->recipe.env[2].decay=(uint32_t)mp_get(b+292,4);
    t->recipe.env[2].end=(uint16_t)mp_get(b+296,2);
    t->recipe.env[3].attack=(uint32_t)mp_get(b+298,4);
    t->recipe.env[3].hold=(uint32_t)mp_get(b+302,4);
    t->recipe.env[3].decay=(uint32_t)mp_get(b+306,4);
    t->recipe.env[3].end=(uint16_t)mp_get(b+310,2);
    t->recipe.pair[0].amount=(uint16_t)mp_get(b+312,2);
    t->recipe.pair[0].level=(uint16_t)mp_get(b+314,2);
    t->recipe.pair[0].mode=(uint8_t)mp_get(b+316,1);
    t->recipe.pair[1].amount=(uint16_t)mp_get(b+317,2);
    t->recipe.pair[1].level=(uint16_t)mp_get(b+319,2);
    t->recipe.pair[1].mode=(uint8_t)mp_get(b+321,1);
    t->recipe.pcm[0].start=(uint16_t)mp_get(b+322,2);
    t->recipe.pcm[0].end=(uint16_t)mp_get(b+324,2);
    t->recipe.pcm[0].loop=(uint8_t)mp_get(b+326,1);
    t->recipe.pcm[0].reverse=(uint8_t)mp_get(b+327,1);
    t->recipe.pcm[1].start=(uint16_t)mp_get(b+328,2);
    t->recipe.pcm[1].end=(uint16_t)mp_get(b+330,2);
    t->recipe.pcm[1].loop=(uint8_t)mp_get(b+332,1);
    t->recipe.pcm[1].reverse=(uint8_t)mp_get(b+333,1);
    t->recipe.pcm[2].start=(uint16_t)mp_get(b+334,2);
    t->recipe.pcm[2].end=(uint16_t)mp_get(b+336,2);
    t->recipe.pcm[2].loop=(uint8_t)mp_get(b+338,1);
    t->recipe.pcm[2].reverse=(uint8_t)mp_get(b+339,1);
    t->recipe.pcm[3].start=(uint16_t)mp_get(b+340,2);
    t->recipe.pcm[3].end=(uint16_t)mp_get(b+342,2);
    t->recipe.pcm[3].loop=(uint8_t)mp_get(b+344,1);
    t->recipe.pcm[3].reverse=(uint8_t)mp_get(b+345,1);
    t->recipe.filter.cutoff=(uint16_t)mp_get(b+346,2);
    t->recipe.filter.resonance=(uint16_t)mp_get(b+348,2);
    t->recipe.filter.drive=(uint16_t)mp_get(b+350,2);
    t->recipe.filter.mode=(uint8_t)mp_get(b+352,1);
    t->adsr.attack_ms=(uint16_t)mp_get(b+353,2);t->adsr.decay_ms=(uint16_t)mp_get(b+355,2);
    t->adsr.sustain=(uint16_t)mp_get(b+357,2);t->adsr.release_ms=(uint16_t)mp_get(b+359,2);
    t->adsr.enabled=b[361];t->direct_choice=b[362];
    t->transpose=(int8_t)b[363];t->fine=(int8_t)b[364];t->delay=b[365];t->velocity=b[366];t->mixer_level=b[367];
    for(unsigned k=0;k<MS_PROJECT_FX;++k)t->fx[k]=(int8_t)b[368+k];
    for(unsigned k=0;k<8;++k)t->arp[k]=b[378+k];
    return 1;
}
static int mp_track_valid(const ms_project_track *t)
{
    static const uint8_t lo[8]={0,0,1,1,0,0,0,0},hi[8]={14,9,4,127,100,127,1,1};
    for(unsigned i=0;i<8;++i)if(t->arp[i]<lo[i]||t->arp[i]>hi[i])return 0;
    if(t->transpose< -36||t->transpose>36||t->fine< -50||t->fine>50||t->delay>50||t->velocity>127||t->mixer_level>127)return 0;
    if(!ms_adsr_valid(&t->adsr)||(t->direct_choice!=MS_NONE&&t->direct_choice>=MS_SAMPLE_SLOTS)||t->configured>1||t->enabled>1||t->channel<1||t->channel>16||
       t->low>t->high||t->high>127||!t->vlow||t->vlow>t->vhigh||t->vhigh>127||
       t->volume>32768||t->live.level>32768||t->live.cutoff>32768||
       t->live.attack>32768||t->live.release>32768||
       (t->direct_slot!=MS_NONE&&t->direct_slot>=MS_SAMPLE_SLOTS)||
       (t->direct_slot==MS_NONE&&t->direct_crc))return 0;
    if(t->configured) {
        /* Validate without depending on loaded samples. Geometry is checked
         * against actual sources separately when applying the project. */
        static const ms_bank empty={.generation=1};
        ms_plan plan;
        if(!ms_plan_compile(&plan,&empty,&t->recipe))return 0;
    }
    return 1;
}
void ms_project_track_default(ms_project_track *t,unsigned i)
{
    *t=(ms_project_track){0};
    t->direct_slot=t->direct_choice=MS_NONE;ms_adsr_default(&t->adsr);t->enabled=1;t->channel=(uint8_t)(i+1);
    t->high=t->vhigh=127;t->vlow=1;t->volume=32768;t->mixer_level=104;
    t->arp[1]=2;t->arp[2]=1;t->arp[3]=64;t->arp[5]=127;
    t->live=(ms_live){32768,32768,512,64};
}
void ms_project_default(ms_project *s)
{
    *s=(ms_project){0};s->local_all=1;s->eq_on=1;
    for(unsigned i=0;i<MS_TRACKS;++i)ms_project_track_default(&s->track[i],i);
}
int ms_project_valid(const ms_project *s)
{
    if(!s||s->selected>=MS_TRACKS||s->local_all>1||s->runtime_valid>1||s->eq_on>1)return 0;
    for(unsigned i=0;i<3;++i)if(s->eq[i]< -15||s->eq[i]>15)return 0;
    for(unsigned i=0;i<MS_TRACKS;++i)if(!mp_track_valid(&s->track[i]))return 0;
    if(s->macro_count>MS_MACROS)return 0;
    for(unsigned i=0;i<s->macro_count;++i)if(!ms_macro_row_valid(s->macro[i]))return 0;
    return 1;
}
/* Include playback metadata in the identity; no native padding or pointer. */
static uint32_t mp_fingerprint(const ms_bank *b,unsigned k)
{
    const ms_pcm_sample *a=&b->slot[k];uint8_t meta[16];
    mp_put(meta,a->frames,4);mp_put(meta+4,a->loop_start,4);
    mp_put(meta+8,a->loop_end,4);mp_put(meta+12,ms_rate_hz(b->sample_rate[k]),4);
    return ~mp_crc(mp_crc(UINT32_MAX,meta,16),a->data,(unsigned)ms_pcm_bytes(a));
}
int ms_project_capture(ms_project *s,const ms_pool *p,const ms_catalog *c,unsigned selected,unsigned local_all)
{
    if(!s||!p||!c||p->bank!=&c->bank||p->generation!=c->bank.generation||
       selected>=MS_TRACKS||local_all>1)return 0;
    ms_project_default(s);s->selected=(uint8_t)selected;s->local_all=(uint8_t)local_all;
    for(unsigned i=0;i<MS_TRACKS;++i) {
        const ms_part *a=&p->part[i];ms_project_track *t=&s->track[i];
        t->configured=a->configured;t->recipe=a->recipe;t->live=a->live;t->adsr=a->adsr;t->direct_choice=a->direct_choice;
        t->volume=a->volume;t->pan=a->pan;t->enabled=a->enabled;t->channel=a->channel;
        t->low=a->low;t->high=a->high;t->vlow=a->vlow;t->vhigh=a->vhigh;
        t->direct_slot=a->direct_slot;
        if(a->cache) {
            if(!ms_cache_matches(a->cache,&a->plan))return 0;
            unsigned k;
            for(k=0;k<MS_SAMPLE_SLOTS;++k) {
                const ms_pcm_sample *x=&c->bank.slot[k],*y=&a->cache->sample;
                if(x->data==y->data&&x->frames==y->frames&&x->loop_start==y->loop_start&&
                   x->loop_end==y->loop_end&&ms_rate_hz(c->bank.sample_rate[k])==ms_rate_hz(a->cache->sample_rate))break;
            }
            if(k==MS_SAMPLE_SLOTS)return 0;
            t->direct_slot=t->direct_choice=(uint8_t)k;
        }
        if(t->direct_slot<MS_SAMPLE_SLOTS) {
            if(ms_pcm_valid(&c->bank.slot[t->direct_slot]))t->direct_crc=mp_fingerprint(&c->bank,t->direct_slot);
        }
    }
    return ms_project_valid(s);
}
int ms_project_preflight(const ms_project *s,const ms_pool *p,const ms_catalog *c)
{
    if(!p||!c||p->bank!=&c->bank||p->generation!=c->bank.generation||!ms_project_valid(s))return 0;
    for(unsigned i=0;i<MS_TRACKS;++i) {
        const ms_project_track *t=&s->track[i];ms_plan plan;
        if(t->configured&&!ms_plan_compile(&plan,&c->bank,&t->recipe))return 0;
        /* DIRECT is a logical reference; missing samples are silent. */
    }
    return 1;
}
int ms_project_track_apply_prechecked(const ms_project_track *t,ms_pool *p,unsigned i)
{
    if(!t||!p||i>=MS_TRACKS)return 0;
    ms_pool_stop_track(p,i);ms_part *a=&p->part[i];unsigned limit=a->note_limit;
    *a=(ms_part){0};a->direct_slot=a->direct_choice=MS_NONE;a->note_limit=(uint8_t)limit;
    if(t->configured&&!ms_pool_patch(p,i,&t->recipe,0))return 0;
    if(t->direct_slot<MS_SAMPLE_SLOTS&&!ms_pool_select_direct(p,i,t->direct_slot))return 0;
    a->live=t->live;a->adsr=t->adsr;a->direct_choice=t->direct_choice;a->volume=t->volume;a->pan=t->pan;a->enabled=t->enabled;a->channel=t->channel;
    a->low=t->low;a->high=t->high;a->vlow=t->vlow;a->vhigh=t->vhigh;
    return 1;
}
int ms_project_apply_prechecked(const ms_project *s,ms_pool *p,const ms_catalog *c)
{
    if(!s||!p||!c||p->bank!=&c->bank||p->generation!=c->bank.generation)return 0;
    ms_pool_panic(p);
    for(unsigned i=0;i<MS_TRACKS;++i)if(!ms_project_track_apply_prechecked(&s->track[i],p,i))return 0;
    return 1;
}
int ms_project_apply(const ms_project *s,ms_pool *p,const ms_catalog *c)
{return ms_project_preflight(s,p,c)&&ms_project_apply_prechecked(s,p,c);}
static uint32_t mp_pair_base(unsigned group)
{return MS_PROJECT_A+group*2u*MS_FLASH_SECTOR;}
/* Header: magic, sequence, payload length, presence bitmask (zero is a
 * committed tombstone), pair index, CRC. Each slot has 128 metadata bytes
 * followed by four canonical track records. Absent slots are all zero. */
static void mp_meta_encode(uint8_t *b,const ms_project *s)
{
    for(unsigned i=0;i<MS_PROJECT_META;++i)b[i]=0;
    if(!s)return;
    b[0]=s->selected;b[1]=s->local_all;b[2]=s->runtime_valid;b[3]=s->eq_on;
    for(unsigned i=0;i<3;++i)b[4+i]=(uint8_t)s->eq[i];
    for(unsigned i=0;i<MS_PROJECT_GLOBAL;++i)mp_put(b+8+2*i,(uint16_t)s->global[i],2);
    b[7]=s->macro_count;
    for(unsigned i=0;i<s->macro_count;++i)for(unsigned j=0;j<MS_MACRO_BYTES;++j)b[128+i*MS_MACRO_BYTES+j]=s->macro[i][j];
}
static int mp_meta_decode(ms_project *s,const uint8_t *b,unsigned present)
{
    if(!present){for(unsigned i=0;i<MS_PROJECT_META;++i)if(b[i])return 0;return 1;}
    if(b[0]>=MS_TRACKS||b[1]>1||b[2]>1||b[3]>1||b[7]>MS_MACROS)return 0;
    for(unsigned i=0;i<3;++i)if((int8_t)b[4+i]< -15||(int8_t)b[4+i]>15)return 0;
    for(unsigned i=8+2*MS_PROJECT_GLOBAL;i<128;++i)if(b[i])return 0;
    for(unsigned i=0;i<MS_MACROS;++i){const uint8_t *r=b+128+i*MS_MACRO_BYTES;
        if(i<b[7]){if(!ms_macro_row_valid(r))return 0;}
        else for(unsigned j=0;j<MS_MACRO_BYTES;++j)if(r[j])return 0;}
    if(s){s->selected=b[0];s->local_all=b[1];s->runtime_valid=b[2];s->eq_on=b[3];
        for(unsigned i=0;i<3;++i)s->eq[i]=(int8_t)b[4+i];
        for(unsigned i=0;i<MS_PROJECT_GLOBAL;++i)s->global[i]=mp_signed16(mp_get(b+8+2*i,2));
        s->macro_count=b[7];for(unsigned i=0;i<MS_MACROS;++i)for(unsigned j=0;j<MS_MACRO_BYTES;++j)s->macro[i][j]=b[128+i*MS_MACRO_BYTES+j];}
    return 1;
}
static int mp_scan(const ms_nor_io *io,uint32_t base,unsigned group,uint32_t *seq,unsigned *mask,unsigned want,ms_project *out)
{
    uint8_t h[MP_HEAD],b[MS_PROJECT_TRACK_BYTES],meta[MS_PROJECT_META];
    if(!io->read(io->ctx,base,h,sizeof h))return -1;
    if(mp_get(h,4)!=MP_MAGIC||mp_get(h+8,4)!=MP_PAIR_BYTES||
       h[12]>3||h[13]!=group||mp_get(h+14,2)||mp_get(h+20,4)||
       mp_get(h+24,4)||mp_get(h+28,4))return 0;
    uint32_t crc=mp_crc(UINT32_MAX,h,16);
    for(unsigned k=0;k<2;++k) {
        unsigned present=(h[12]>>k)&1u;
        uint32_t off=base+MP_HEAD+k*MP_RECORD;
        if(!io->read(io->ctx,off,meta,sizeof meta))return -1;
        crc=mp_crc(crc,meta,sizeof meta);
        if(!mp_meta_decode(out&&want==k?out:0,meta,present))return 0;
        for(unsigned i=0;i<MS_TRACKS;++i) {
            if(!io->read(io->ctx,off+MS_PROJECT_META+i*MS_PROJECT_TRACK_BYTES,b,sizeof b))return -1;
            crc=mp_crc(crc,b,sizeof b);
            if(present) {
                ms_project_track t;
                if(!mp_decode(&t,b)||!mp_track_valid(&t))return 0;
                if(out&&want==k)out->track[i]=t;
            } else for(unsigned j=0;j<sizeof b;++j)if(b[j])return 0;
        }
    }
    if(~crc!=mp_get(h+16,4))return 0;
    *seq=mp_get(h+4,4);*mask=h[12];return 1;
}
static int mp_select(const ms_nor_io *io,unsigned group,uint32_t *base,uint32_t *seq,unsigned *mask)
{
    uint32_t lo=mp_pair_base(group),a=0,b=0;unsigned ma=0,mb=0;
    int va=mp_scan(io,lo,group,&a,&ma,2,0),vb=mp_scan(io,lo+MS_FLASH_SECTOR,group,&b,&mb,2,0);
    if(va<0||vb<0)return -1;
    if(!va&&!vb)return 0;
    if(vb&&(!va||(b!=a&&(uint32_t)(b-a)<UINT32_C(0x80000000)))) {*base=lo+MS_FLASH_SECTOR;*seq=b;*mask=mb;}
    else {*base=lo;*seq=a;*mask=ma;}
    return 1;
}
int ms_project_load_slot(const ms_nor_io *io,unsigned slot,ms_project *s,uint32_t *seq)
{
    if(!io||!io->read||!s||!seq||slot>=MS_PROJECT_SLOTS)return -1;
    uint32_t base;unsigned mask=0,group=slot/2,k=slot%2;
    int rc=mp_select(io,group,&base,seq,&mask);
    if(rc!=1)return rc;
    if(!(mask&(1u<<k)))return 0;
    return mp_scan(io,base,group,seq,&mask,k,s)==1?1:-1;
}
static int mp_write_chunk(const ms_nor_io *io,uint32_t off,const uint8_t *b,unsigned n,uint32_t *crc)
{
    uint8_t verify[64];
    *crc=mp_crc(*crc,b,n);
    for(unsigned i=0;i<n;i+=sizeof verify) {
        unsigned len=n-i;if(len>sizeof verify)len=sizeof verify;
        if(!io->program(io->ctx,off+i,b+i,len)||!io->read(io->ctx,off+i,verify,len))return 0;
        for(unsigned j=0;j<len;++j)if(verify[j]!=b[i+j])return 0;
    }
    return 1;
}
static int mp_update(const ms_nor_io *io,unsigned slot,const ms_project *s,unsigned auth,uint32_t *seq)
{
    if(!auth||!io||!io->read||!io->erase||!io->program||!seq||slot>=MS_PROJECT_SLOTS||(s&&!ms_project_valid(s)))return 0;
    unsigned group=slot/2,k=slot%2,mask=0;
    uint32_t base=0,old=0,lo=mp_pair_base(group);
    if(mp_select(io,group,&base,&old,&mask)<0)return 0;
    uint32_t dest=base==lo?lo+MS_FLASH_SECTOR:lo,next=old+1;
    uint8_t h[MP_HEAD]={0},buf[MS_PROJECT_TRACK_BYTES];
    mp_put(h,MP_MAGIC,4);mp_put(h+4,next,4);mp_put(h+8,MP_PAIR_BYTES,4);
    if(!s&&!(mask&(1u<<k))){*seq=old;return 1;}
    h[12]=(uint8_t)(s?(mask|(1u<<k)):(mask&~(1u<<k)));h[13]=(uint8_t)group;
    uint32_t crc=mp_crc(UINT32_MAX,h,16);
    if(!io->erase(io->ctx,dest))return 0;
    for(unsigned j=0;j<2;++j) {
        uint32_t from=base+MP_HEAD+j*MP_RECORD,to=dest+MP_HEAD+j*MP_RECORD;
        uint8_t meta[MS_PROJECT_META]={0};
        if(j==k)mp_meta_encode(meta,s);
        else if((mask&(1u<<j))&&!io->read(io->ctx,from,meta,sizeof meta))return 0;
        if(!mp_write_chunk(io,to,meta,sizeof meta,&crc))return 0;
        for(unsigned i=0;i<MS_TRACKS;++i) {
            if(j==k&&s)mp_encode(buf,&s->track[i]);
            else if(j!=k&&(mask&(1u<<j))) {
                if(!io->read(io->ctx,from+MS_PROJECT_META+i*MS_PROJECT_TRACK_BYTES,buf,sizeof buf))return 0;
            } else for(unsigned z=0;z<sizeof buf;++z)buf[z]=0;
            if(!mp_write_chunk(io,to+MS_PROJECT_META+i*MS_PROJECT_TRACK_BYTES,buf,sizeof buf,&crc))return 0;
        }
    }
    mp_put(h+16,~crc,4);
    if(!io->program(io->ctx,dest,h,sizeof h))return 0;
    uint32_t got;unsigned gotmask;
    if(mp_scan(io,dest,group,&got,&gotmask,2,0)!=1||got!=next||gotmask!=h[12])return 0;
    *seq=next;return 1;
}
int ms_project_save_slot(const ms_nor_io *io,unsigned slot,const ms_project *s,unsigned auth,uint32_t *seq)
{return s&&mp_update(io,slot,s,auth,seq);}
int ms_project_erase_slot(const ms_nor_io *io,unsigned slot,unsigned auth,uint32_t *seq)
{return mp_update(io,slot,0,auth,seq);}
int ms_project_presence(const ms_nor_io *io,unsigned *mask)
{
    if(!io||!io->read||!mask)return 0;
    *mask=0;
    for(unsigned g=0;g<2;++g){uint32_t b=0,s=0;unsigned m=0;int rc=mp_select(io,g,&b,&s,&m);
        if(rc<0)return 0;
        if(rc==1)*mask|=m<<(2*g);}
    return 1;
}
int ms_project_load(const ms_nor_io *io,ms_project *s,uint32_t *seq)
{return ms_project_load_slot(io,0,s,seq);}
int ms_project_save(const ms_nor_io *io,const ms_project *s,unsigned auth,uint32_t *seq)
{return ms_project_save_slot(io,0,s,auth,seq);}

/* Independent portable resources. The canonical payload uses the same
 * validated wire fields as MSP6, not C structs or raw NOR sectors. */
#define MP_PORT_PATCH UINT32_C(0x314b534d) /* MSK1 */
#define MP_PORT_PROJECT UINT32_C(0x314a534d) /* MSJ1 */
static uint64_t mp_dependencies(const ms_project_track *t)
{
    uint64_t m=0;
    if(t->configured)for(unsigned o=0;o<MS_PCM_OSCS;++o)
        if(t->recipe.osc[o].enabled&&t->recipe.osc[o].slot<MS_SAMPLE_SLOTS)
            m|=UINT64_C(1)<<t->recipe.osc[o].slot;
    if(t->direct_slot<MS_SAMPLE_SLOTS)m|=UINT64_C(1)<<t->direct_slot;
    if(t->direct_choice<MS_SAMPLE_SLOTS)m|=UINT64_C(1)<<t->direct_choice;
    return m;
}
static void mp_patch_only(ms_project_track *dst,const ms_project_track *src)
{
    dst->configured=src->configured;dst->recipe=src->recipe;
    dst->live=src->live;dst->adsr=src->adsr;
}
unsigned ms_portable_encode(uint8_t *b,unsigned capacity,const ms_project *p,unsigned kind,unsigned track)
{
    unsigned size=kind==MS_PORTABLE_PATCH?MS_PORTABLE_PATCH_BYTES:
        kind==MS_PORTABLE_PROJECT?MS_PORTABLE_PROJECT_BYTES:0;
    if(!b||!size||capacity<size||!ms_project_valid(p))return 0;
    uint64_t deps=0;
    if(kind==MS_PORTABLE_PATCH){
        if(track>=MS_TRACKS||!p->track[track].configured)return 0;
        ms_project_track t;ms_project_track_default(&t,0);mp_patch_only(&t,&p->track[track]);
        mp_encode(b+MS_PORTABLE_HEAD,&t);deps=mp_dependencies(&t);
    }else{
        mp_meta_encode(b+MS_PORTABLE_HEAD,p);
        for(unsigned i=0;i<MS_TRACKS;++i){
            mp_encode(b+MS_PORTABLE_HEAD+MS_PROJECT_META+i*MS_PROJECT_TRACK_BYTES,&p->track[i]);
            deps|=mp_dependencies(&p->track[i]);
        }
    }
    mp_put(b,kind==MS_PORTABLE_PATCH?MP_PORT_PATCH:MP_PORT_PROJECT,4);
    mp_put(b+4,size-MS_PORTABLE_HEAD,4);mp_put(b+8,(uint32_t)deps,4);mp_put(b+12,(uint32_t)(deps>>32),4);
    mp_put(b+16,~mp_crc(mp_crc(UINT32_MAX,b,16),b+MS_PORTABLE_HEAD,size-MS_PORTABLE_HEAD),4);
    return size;
}
int ms_portable_decode(const uint8_t *b,unsigned n,unsigned kind,ms_project *p,unsigned track)
{
    unsigned size=kind==MS_PORTABLE_PATCH?MS_PORTABLE_PATCH_BYTES:
        kind==MS_PORTABLE_PROJECT?MS_PORTABLE_PROJECT_BYTES:0;
    if(!b||!p||!size||n!=size||mp_get(b,4)!=(kind==MS_PORTABLE_PATCH?MP_PORT_PATCH:MP_PORT_PROJECT)||
       mp_get(b+4,4)!=size-MS_PORTABLE_HEAD||
       mp_get(b+16,4)!=~mp_crc(mp_crc(UINT32_MAX,b,16),b+MS_PORTABLE_HEAD,size-MS_PORTABLE_HEAD))return 0;
    uint64_t deps=0,stored=(uint64_t)mp_get(b+8,4)|((uint64_t)mp_get(b+12,4)<<32);
    if(kind==MS_PORTABLE_PATCH){
        ms_project_track t,canonical;uint8_t encoded[MS_PROJECT_TRACK_BYTES];
        if(track>=MS_TRACKS||!ms_project_valid(p)||!mp_decode(&t,b+MS_PORTABLE_HEAD)||!mp_track_valid(&t)||!t.configured)return 0;
        ms_project_track_default(&canonical,0);mp_patch_only(&canonical,&t);mp_encode(encoded,&canonical);
        for(unsigned i=0;i<sizeof encoded;++i)if(encoded[i]!=b[MS_PORTABLE_HEAD+i])return 0;
        if(mp_dependencies(&canonical)!=stored)return 0;
        mp_patch_only(&p->track[track],&canonical);
        p->track[track].direct_slot=MS_NONE;p->track[track].direct_crc=0;
        return 1;
    }
    /* Validate every field before changing the caller's project. */
    if(!mp_meta_decode(0,b+MS_PORTABLE_HEAD,1))return 0;
    for(unsigned i=0;i<MS_TRACKS;++i){
        ms_project_track t;
        if(!mp_decode(&t,b+MS_PORTABLE_HEAD+MS_PROJECT_META+i*MS_PROJECT_TRACK_BYTES)||!mp_track_valid(&t))return 0;
        deps|=mp_dependencies(&t);
    }
    if(deps!=stored)return 0;
    ms_project_default(p);mp_meta_decode(p,b+MS_PORTABLE_HEAD,1);
    for(unsigned i=0;i<MS_TRACKS;++i)mp_decode(&p->track[i],b+MS_PORTABLE_HEAD+MS_PROJECT_META+i*MS_PROJECT_TRACK_BYTES);
    return 1;
}
