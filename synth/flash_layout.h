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
       MS_WAVE_SECTORS=(MS_WAVE_HI-MS_WAVE_LO)/MS_FLASH_SECTOR };
_Static_assert(MS_WAVE_SECTORS==67,"unexpected sample capacity");
static inline int ms_flash_wave_range(uint32_t off,uint32_t bytes)
{ return bytes&&off>=MS_WAVE_LO&&off<MS_WAVE_HI&&bytes<=MS_WAVE_HI-off; }
static inline int ms_flash_dir_range(uint32_t off,uint32_t bytes)
{ return bytes&&off>=MS_DIR_A&&off<MS_PROJECT_A&&bytes<=MS_PROJECT_A-off; }
static inline int ms_flash_project_range(uint32_t off,uint32_t bytes)
{ return bytes&&off>=MS_PROJECT_A&&off<MS_WAVE_LO&&bytes<=MS_WAVE_LO-off; }
#endif
