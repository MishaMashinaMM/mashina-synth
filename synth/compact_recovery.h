/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef MS_COMPACT_RECOVERY_H
#define MS_COMPACT_RECOVERY_H
#include "compact_layout.h"
/* All calls serialized, audio stopped, flash HAL owns hardware parking.
 * No automatic physical writes: caller explicitly authorizes recovery.
 * allow() must verify directory sequence, empty destination slot and that
 * the intended byte interval overlaps no committed sample. */
typedef struct {
    void *ctx;
    int (*read)(void *,uint32_t,void *,unsigned);
    int (*erase)(void *,uint32_t);
    int (*program)(void *,uint32_t,const void *,unsigned);
    int (*allow)(void *,uint32_t,unsigned,uint32_t,uint32_t);
} ms_compact_io;
enum { MS_COMPACT_FAULT=-1, MS_COMPACT_PENDING=0, MS_COMPACT_READY=1,
       MS_COMPACT_AMBIGUOUS=-2 };
/* READY: clean journal; PENDING: write authorization required;
 * AMBIGUOUS: invalid committed header, no data writes performed.
 * Caller may clear ambiguous journal only after verifying all live
 * directory payload CRCs under the same mutation lock. */
int ms_compact_recover(const ms_compact_io *,unsigned authorized);
int ms_compact_clear_verified(const ms_compact_io *,unsigned authorized);
int ms_compact_prepare(const ms_compact_io *,ms_extent,unsigned slot,uint32_t seq);
#endif
