/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef MS_MACRO_MODEL_H
#define MS_MACRO_MODEL_H
#include <stdint.h>
/* Stable seven-byte disk/wire record: CC, track/channel, family, packed
 * page/target/knob (or explicit index), flags, normalized endpoints A/B. */
enum { MS_MACROS=32, MS_MACRO_BYTES=7, MS_MC_HOME=1, MS_MC_ENV, MS_MC_LFO,
       MS_MC_OSC, MS_MC_TABLE, MS_MC_GRAIN, MS_MC_PATCH, MS_MC_TRACK_FX,
       MS_MC_GLOBAL_FX, MS_MC_MIX, MS_MC_EQ };
enum { MS_MC_TGL=1,MS_MC_REV=2,MS_MC_ON=4 };
static inline int ms_macro_cc_valid(unsigned cc)
{return cc>=2&&cc<120&&cc!=6&&cc!=11&&cc!=32&&cc!=38&&cc!=64&&!(cc>=85&&cc<=90)&&!(cc>=96&&cc<=101);}
static inline int ms_macro_address_valid(unsigned type,unsigned id)
{
    unsigned page=id>>6,target=(id>>2)&15u,k=id&3u;
    switch(type){
    case MS_MC_HOME:return id<4;
    case MS_MC_ENV:return id<20;
    case MS_MC_LFO:return id<4||(page==1&&target==0)||(page==2&&k==3);
    case MS_MC_OSC:return page==0&&target<4&&k>0;
    case MS_MC_TABLE:return page==1&&target<4&&k==3;
    case MS_MC_GRAIN:return target<4&&((page==1&&k>0)||(page==2&&k<3));
    case MS_MC_PATCH:return target==0&&((page==0&&k>0)||(page==1&&(k&1))||(page==2&&k<3));
    case MS_MC_TRACK_FX:return id<10;
    case MS_MC_GLOBAL_FX:return id<56&&id!=2; /* routing is never a macro target */
    case MS_MC_MIX:return id<2;
    case MS_MC_EQ:return id<3;
    default:return 0;
    }
}
static inline int ms_macro_row_valid(const uint8_t *r)
{return ms_macro_cc_valid(r[0])&&(r[1]>>4)<4&&ms_macro_address_valid(r[2],r[3])&&r[4]<=7&&r[5]<=127&&r[6]<=127;}
static inline unsigned ms_macro_value(const uint8_t *r,unsigned value)
{
    unsigned a=r[4]&MS_MC_REV?r[6]:r[5],b=r[4]&MS_MC_REV?r[5]:r[6];
    return r[4]&MS_MC_TGL?(value<64?a:b):(a*(127-value)+b*value+63)/127;
}
#endif
