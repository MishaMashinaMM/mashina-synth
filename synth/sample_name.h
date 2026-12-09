/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef MS_SAMPLE_NAME_H
#define MS_SAMPLE_NAME_H
#include <stdint.h>
enum { MS_SAMPLE_NAME=16 };
static inline void ms_name_copy(char *out,const char *in)
{
    unsigned i=0;
    for(;i<MS_SAMPLE_NAME-1&&in&&in[i];++i){unsigned c=(uint8_t)in[i];out[i]=(char)(c>=32&&c<=126?c:'_');}
    for(;i<MS_SAMPLE_NAME;++i)out[i]=0;
}
static inline int ms_name_valid(const char *name)
{
    unsigned zero=0;
    for(unsigned i=0;i<MS_SAMPLE_NAME;++i){unsigned c=(uint8_t)name[i];if(!c)zero=1;else if(zero||c<32||c>126)return 0;}
    return zero;
}
static inline void ms_name_default(char *out,unsigned k)
{
    ms_name_copy(out,"SAMPLE 00");out[7]=(char)('0'+(k+1)/10);out[8]=(char)('0'+(k+1)%10);
}
#endif
