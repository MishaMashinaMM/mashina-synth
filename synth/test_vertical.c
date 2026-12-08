/* SPDX-License-Identifier: GPL-3.0-only */
#include "grain_page.h"
#include <assert.h>
#include <stdio.h>
int main(void)
{
    for(unsigned k=0;k<4;++k) {
        assert(MS_BAR_X(k)>=0&&MS_BAR_X(k)+MS_BAR_W<=240);
        if(k) assert(MS_BAR_X(k-1)+MS_BAR_W<MS_BAR_X(k));
    }
    assert(MS_BAR_Y+MS_BAR_H<=222);
    assert(MS_BAR_TOP+MS_BAR_LEN<MS_BAR_KNOB_Y);
    assert(MS_BAR_LEFT+MS_BAR_WIDTH<MS_BAR_W);
    for(unsigned mode=0;mode<3;++mode)
        for(int v=0;v<=1000;++v) {
            ms_bar_geometry g=ms_bar_geometry_of(mode,v);
            assert(g.y>=MS_BAR_TOP+2&&g.height>=0&&g.y+g.height<=MS_BAR_TOP+MS_BAR_LEN-2);
        }
    assert(ms_bar_geometry_of(MS_BAR_UNIPOLAR,0).height==0);
    assert(ms_bar_geometry_of(MS_BAR_BIPOLAR,500).height==0);
    assert(ms_bar_geometry_of(MS_BAR_BIPOLAR,0).y>MS_BAR_TOP+MS_BAR_LEN/2);
    assert(ms_bar_geometry_of(MS_BAR_BIPOLAR,1000).y==MS_BAR_TOP+2);
    assert(ms_bar_geometry_of(MS_BAR_SELECTOR,0).y>ms_bar_geometry_of(MS_BAR_SELECTOR,1000).y);
    assert(ms_grain_controls[0][3].kind==MS_BAR_BIPOLAR);
    assert(ms_grain_controls[1][3].kind==MS_BAR_SELECTOR);
    puts("Four vertical columns, screen bounds, bipolar zero, selector geometry and granular page semantics passed");
    return 0;
}
