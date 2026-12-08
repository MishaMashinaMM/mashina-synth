/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef MASHINA_SYNTH_BANK_H
#define MASHINA_SYNTH_BANK_H
#include "engine.h"
enum { MS_BANK_HEADER=144 };
typedef struct {
    uint32_t offset,frames,loop_start,loop_end;
} ms_bank_entry;
typedef struct {
    ms_bank_entry slot[MS_PCM_SLOTS];
    uint32_t bytes,crc,frames;
} ms_bank_info;
/* MSB1 canonical little-endian PCM16 bank. No allocations or flash writes.
 * inspect validates the ENTIRE source before returning an index. */
uint32_t ms_bank_crc32(const uint8_t *,size_t);
int ms_bank_inspect(ms_bank_info *,const uint8_t *,size_t);
/* Native/offline copy decoder. Caller owns disjoint PCM buffer, immutable
 * until every voice has stopped. On failure bank/storage remain unchanged.
 * generation is assigned by the caller and must change for every load. */
int ms_bank_decode(ms_bank *,int16_t *,size_t,const uint8_t *,size_t,uint64_t generation);
#endif
