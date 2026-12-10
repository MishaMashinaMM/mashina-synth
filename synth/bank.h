/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef MASHINA_SYNTH_BANK_H
#define MASHINA_SYNTH_BANK_H
#include "engine.h"
#include "sample_name.h"
static inline unsigned ms_universal_stride(const uint8_t *p){return p[3]=='2'?16u:32u;}
enum { MS_BANK_HEADER=144, MS_FROZEN_HEADER=80 };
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
/* MFB1: four frozen PCM slots, optional sparse entries, identical entry
 * encoding. No recipe promised by a waveform-only transfer. */
int ms_frozen_inspect(ms_bank_info *,const uint8_t *,size_t);
/* Source pool preflight counts the whole bank including header. */
typedef struct { uint32_t used,free_bytes; uint8_t samples; } ms_source_usage;
int ms_bank_usage(ms_source_usage *,const ms_bank_info *,uint32_t capacity);
/* Native/offline copy decoder. Caller owns disjoint PCM buffer, immutable
 * until every voice has stopped. On failure bank/storage remain unchanged.
 * generation is assigned by the caller and must change for every load. */
/* Zero-copy mapping of a validated complete byte range. The backing bytes
 * must remain readable and immutable until every voice/cache reference is
 * detached. Call only outside the real-time audio path. */
int ms_bank_map(ms_bank *,const uint8_t *,size_t,uint64_t generation);
int ms_bank_decode(ms_bank *,int16_t *,size_t,const uint8_t *,size_t,uint64_t generation);
/* MSU2 sparse universal transport. 16-byte header, sorted 16-byte
 * entries, contiguous payload. Entry tag low byte slot, next 16 bits
 * sample rate in Hz, top byte zero. Access entries in sequence after validation. */
int ms_universal_inspect(const uint8_t *,size_t,unsigned *count);
int ms_universal_entry(const uint8_t *,size_t,unsigned index,uint32_t *position,unsigned *slot,unsigned *shift,ms_pcm_sample *);
#endif
