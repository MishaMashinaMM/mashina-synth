/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef MS_FLASH_LAYOUT_H
#define MS_FLASH_LAYOUT_H
#include <stdint.h>
/* Candidate SYNTH-only layout inside the established application-owned
 * data window. Never extend into app/OTA/stock/BT/USR/key sectors. */
enum { MS_FLASH_SECTOR=4096, MS_STORE_LO=0x97000, MS_STORE_HI=0xe0000,
       MS_DIR_A=MS_STORE_LO, MS_DIR_B=MS_DIR_A+MS_FLASH_SECTOR,
       MS_PROJECT_A=MS_DIR_B+MS_FLASH_SECTOR, MS_PROJECT_B=MS_PROJECT_A+MS_FLASH_SECTOR,
       MS_PROJECT_C=MS_PROJECT_B+MS_FLASH_SECTOR, MS_PROJECT_D=MS_PROJECT_C+MS_FLASH_SECTOR,
       MS_WAVE_LO=MS_PROJECT_D+MS_FLASH_SECTOR, MS_WAVE_HI=MS_STORE_HI,
       MS_WAVE_MAIN=(MS_WAVE_HI-MS_WAVE_LO)/MS_FLASH_SECTOR,
       MS_WAVE_TAIL_LO=0x8b000, MS_WAVE_TAIL_HI=0x93000,
       MS_WAVE_TAIL=(MS_WAVE_TAIL_HI-MS_WAVE_TAIL_LO)/MS_FLASH_SECTOR,
       MS_WAVE_RETIRED_LO=0xe5000, MS_WAVE_RETIRED_HI=0xe8000,
       MS_WAVE_RETIRED=(MS_WAVE_RETIRED_HI-MS_WAVE_RETIRED_LO)/MS_FLASH_SECTOR,
       MS_WAVE_SECTORS=MS_WAVE_MAIN+MS_WAVE_TAIL+MS_WAVE_RETIRED };
_Static_assert(MS_WAVE_SECTORS==78,"unexpected sample capacity");
static inline uint32_t ms_flash_wave_address(unsigned i)
{if(i<MS_WAVE_MAIN)return MS_WAVE_LO+i*MS_FLASH_SECTOR;
 if(i<MS_WAVE_MAIN+MS_WAVE_TAIL)return MS_WAVE_TAIL_LO+(i-MS_WAVE_MAIN)*MS_FLASH_SECTOR;
 if(i<MS_WAVE_SECTORS)return MS_WAVE_RETIRED_LO+(i-MS_WAVE_MAIN-MS_WAVE_TAIL)*MS_FLASH_SECTOR;
 return 0;}
static inline unsigned ms_flash_wave_segment_end(unsigned i)
{return i<MS_WAVE_MAIN?MS_WAVE_MAIN:i<MS_WAVE_MAIN+MS_WAVE_TAIL?MS_WAVE_MAIN+MS_WAVE_TAIL:MS_WAVE_SECTORS;}
static inline int ms_flash_wave_range(uint32_t off,uint32_t bytes)
{ return bytes&&((off>=MS_WAVE_LO&&off<MS_WAVE_HI&&bytes<=MS_WAVE_HI-off)||
 (off>=MS_WAVE_TAIL_LO&&off<MS_WAVE_TAIL_HI&&bytes<=MS_WAVE_TAIL_HI-off)||
 (off>=MS_WAVE_RETIRED_LO&&off<MS_WAVE_RETIRED_HI&&bytes<=MS_WAVE_RETIRED_HI-off)); }
static inline int ms_flash_dir_range(uint32_t off,uint32_t bytes)
{ return bytes&&off>=MS_DIR_A&&off<MS_PROJECT_A&&bytes<=MS_PROJECT_A-off; }
static inline int ms_flash_project_range(uint32_t off,uint32_t bytes)
{ return bytes&&off>=MS_PROJECT_A&&off<MS_WAVE_LO&&bytes<=MS_WAVE_LO-off; }
#endif
