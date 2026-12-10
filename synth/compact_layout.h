/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef MS_COMPACT_LAYOUT_H
#define MS_COMPACT_LAYOUT_H
#include "flash_layout.h"
#include "space.h"
/* Experimental only: reserve the last two retired sectors. The existing
 * sector allocator and MSD4 backend remain unchanged until integration. */
enum { MS_COMPACT_UNIT=16, MS_COMPACT_PER_SECTOR=MS_FLASH_SECTOR/MS_COMPACT_UNIT,
       MS_COMPACT_MAIN=MS_WAVE_MAIN*MS_COMPACT_PER_SECTOR,
       MS_COMPACT_TAIL=MS_WAVE_TAIL*MS_COMPACT_PER_SECTOR,
       MS_COMPACT_RETIRED=(MS_WAVE_RETIRED-2)*MS_COMPACT_PER_SECTOR,
       MS_COMPACT_UNITS=MS_COMPACT_MAIN+MS_COMPACT_TAIL+MS_COMPACT_RETIRED,
       MS_COMPACT_SCRATCH=MS_WAVE_RETIRED_HI-2*MS_FLASH_SECTOR,
       MS_COMPACT_JOURNAL=MS_WAVE_RETIRED_HI-MS_FLASH_SECTOR };
_Static_assert(MS_COMPACT_UNITS==19456 && MS_COMPACT_UNITS<=UINT16_MAX,"compact geometry");
static inline unsigned ms_compact_segment_end(unsigned u)
{return u<MS_COMPACT_MAIN?MS_COMPACT_MAIN:u<MS_COMPACT_MAIN+MS_COMPACT_TAIL?
    MS_COMPACT_MAIN+MS_COMPACT_TAIL:MS_COMPACT_UNITS;}
static inline int ms_compact_range(uint32_t off,uint32_t n)
{return n&&((off>=MS_WAVE_LO&&off<MS_WAVE_HI&&n<=MS_WAVE_HI-off)||
    (off>=MS_WAVE_TAIL_LO&&off<MS_WAVE_TAIL_HI&&n<=MS_WAVE_TAIL_HI-off)||
    (off>=MS_WAVE_RETIRED_LO&&off<MS_COMPACT_SCRATCH&&n<=MS_COMPACT_SCRATCH-off));}
static inline int ms_compact_extent(ms_extent e,uint32_t *off,uint32_t *bytes)
{
    if(!off||!bytes||!e.count||e.first>=MS_COMPACT_UNITS||
       e.count>ms_compact_segment_end(e.first)-e.first)return 0;
    uint32_t base=ms_flash_wave_address(e.first/MS_COMPACT_PER_SECTOR);
    if(!base)return 0;
    *off=base+(e.first%MS_COMPACT_PER_SECTOR)*MS_COMPACT_UNIT;
    *bytes=e.count*MS_COMPACT_UNIT;
    return ms_compact_range(*off,*bytes);
}
#endif
