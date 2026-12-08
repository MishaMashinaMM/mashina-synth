/* SPDX-License-Identifier: GPL-3.0-only */
#include "filter_page.h"
const ms_grain_control ms_filter_controls[MS_KNOBS]={
    {"TYPE",0,4,MS_BAR_SELECTOR},{"CUTOFF",0,32768,MS_BAR_UNIPOLAR},
    {"RESONANCE",0,32768,MS_BAR_UNIPOLAR},{"DRIVE",0,32768,MS_BAR_UNIPOLAR}
};
const char *const ms_filter_names[5]={"OFF","LP","HP","BP","NOTCH"};
void ms_filter_default(ms_synth_filter *f) { *f=(ms_synth_filter){16384,0,0,MS_FILTER_OFF}; }
int ms_filter_set(ms_synth_filter *f,unsigned k,int32_t x)
{
    if(!f||k>=MS_KNOBS||x<ms_filter_controls[k].min||x>ms_filter_controls[k].max) return 0;
    switch(k) {
    case 0:f->mode=(uint8_t)x;break;
    case 1:f->cutoff=(uint16_t)x;break;
    case 2:f->resonance=(uint16_t)x;break;
    case 3:f->drive=(uint16_t)x;break;
    }
    return 1;
}
int32_t ms_filter_get(const ms_synth_filter *f,unsigned k)
{
    if(!f||k>=MS_KNOBS) return 0;
    switch(k) {
    case 0:return f->mode;
    case 1:return f->cutoff;
    case 2:return f->resonance;
    default:return f->drive;
    }
}
