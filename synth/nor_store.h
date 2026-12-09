/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef MS_NOR_STORE_H
#define MS_NOR_STORE_H
#include "directory.h"
#include "catalog.h"
/* HAL owns hardware ID, XIP setup, audio/core parking, and watchdog.
 * Every mutation is explicit and serialized. No automatic formatting. */
typedef struct {
    void *ctx;
    int (*read)(void *,uint32_t,void *,unsigned);
    int (*erase)(void *,uint32_t);
    int (*program)(void *,uint32_t,const void *,unsigned);
    const void *(*map)(void *,uint32_t,unsigned);
} ms_nor_io;
typedef struct {
    ms_nor_io hal;
    ms_directory directory;
    ms_catalog *catalog;
    uint32_t sequence;
    ms_extent pending;
    uint32_t written;
    uint8_t mounted, writable, fault, slot, pcm8;
} ms_nor_store;
int ms_nor_init(ms_nor_store *,const ms_nor_io *);
/* Mount only verified records; fail closed on any payload CRC mismatch.
 * write_authorized is separate from read access. No erase on boot. */
int ms_nor_mount(ms_nor_store *,ms_catalog *,uint64_t generation,unsigned write_authorized);
/* Destructive explicit clean install, caller must own installation lock.
 * Invalidate metadata, not a full privacy wipe; unreferenced wave bytes
 * are never exposed and are erased before reuse. Caller stops all audio,
 * discards RAM state and must not release installation lock on failure. */
int ms_nor_clean_install(ms_nor_store *,unsigned backup_confirmed);
ms_catalog_io ms_nor_catalog_io(ms_nor_store *);
#endif
