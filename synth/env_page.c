/* SPDX-License-Identifier: GPL-3.0-only */
#include "env_page.h"
const ms_grain_control ms_env_controls[MS_KNOBS]={
    {"ATTACK",0,10000,MS_BAR_UNIPOLAR},{"HOLD",0,10000,MS_BAR_UNIPOLAR},
    {"DECAY",0,10000,MS_BAR_UNIPOLAR},{"END LEVEL",0,32768,MS_BAR_UNIPOLAR}
};
void ms_env_default(ms_mod_env *e) { *e=(ms_mod_env){4410,0,22050,0}; }
int ms_env_set(ms_mod_env *e,unsigned k,int32_t x)
{
    if(!e||k>=MS_KNOBS||x<ms_env_controls[k].min||x>ms_env_controls[k].max) return 0;
    uint32_t n=((uint32_t)x*441u+5u)/10u;
    switch(k) {
    case 0:e->attack=n;break;
    case 1:e->hold=n;break;
    case 2:e->decay=n;break;
    case 3:e->end=(uint16_t)x;break;
    }
    return 1;
}
int32_t ms_env_get(const ms_mod_env *e,unsigned k)
{
    if(!e||k>=MS_KNOBS) return 0;
    if(k==3) return e->end;
    uint32_t n=k==0?e->attack:k==1?e->hold:e->decay;
    if(n>MS_ENV_MAX_FRAMES) n=MS_ENV_MAX_FRAMES;
    return (int32_t)((n*10u+220u)/441u);
}
