/* SPDX-License-Identifier: GPL-3.0-only */
#include "pair_page.h"
const ms_grain_control ms_pair_controls[MS_PAIR_PAGES][MS_KNOBS]={
    {{"A MODE",0,4,MS_BAR_SELECTOR},{"A AMOUNT",0,32768,MS_BAR_UNIPOLAR},
     {"B MODE",0,4,MS_BAR_SELECTOR},{"B AMOUNT",0,32768,MS_BAR_UNIPOLAR}},
    {{"A LEVEL",0,32768,MS_BAR_UNIPOLAR},{"B LEVEL",0,32768,MS_BAR_UNIPOLAR},
     {"FOLD",0,32768,MS_BAR_UNIPOLAR},{"",0,0,MS_BAR_TEXT}}
};
const char *const ms_pair_names[5]={"ADD","RING","AM","DIFF","XFADE"};
void ms_pair_default(ms_recipe *r)
{
    r->interaction=MS_PAIRS;
    for(unsigned i=0;i<MS_PAIRS_COUNT;++i) r->pair[i]=(ms_pair){32768,16384,MS_PAIR_ADD};
}
int ms_pair_set(ms_recipe *r,unsigned p,unsigned k,int32_t x)
{
    if(!r||p>=MS_PAIR_PAGES||k>=MS_KNOBS||x<ms_pair_controls[p][k].min||
       x>ms_pair_controls[p][k].max||(p==1&&k==3)) return 0;
    if(!p) {
        if(k&1u) r->pair[k/2].amount=(uint16_t)x;
        else r->pair[k/2].mode=(uint8_t)x;
    } else if(k<2) r->pair[k].level=(uint16_t)x;
    else r->fold=(uint16_t)x;
    return 1;
}
int32_t ms_pair_get(const ms_recipe *r,unsigned p,unsigned k)
{
    if(!r||p>=MS_PAIR_PAGES||k>=MS_KNOBS) return 0;
    if(!p) return k&1u?r->pair[k/2].amount:r->pair[k/2].mode;
    return k<2?r->pair[k].level:k==2?r->fold:0;
}
