/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef MS_DIRECTORY_H
#define MS_DIRECTORY_H
#include "flash_layout.h"
#include "space.h"
#include "sample_name.h"
/* Stable on-flash encoding, not native struct bytes. A directory contains
 * only committed samples. Wave bytes are verified separately before mapping. */
typedef struct {
    uint16_t first,count,rate;
    uint32_t frames,loop_start,loop_end,crc;
    uint8_t pcm8;
} ms_dir_entry;
typedef struct { ms_dir_entry slot[MS_SAMPLE_SLOTS]; char name[MS_SAMPLE_SLOTS][MS_SAMPLE_NAME]; } ms_directory;
typedef struct {
    void *ctx;
    /* 1 = success. read/program are bounded to directory sectors;
     * program takes RAM bytes, erase takes one aligned sector. */
    int (*read)(void *,uint32_t,void *,unsigned);
    int (*erase)(void *,uint32_t);
    int (*program)(void *,uint32_t,const void *,unsigned);
} ms_dir_io;
int ms_directory_valid(const ms_directory *);
/* 1=loaded, 0=no valid directory, -1=read failure or bad arguments.
 * Never initializes or erases automatically. */
int ms_directory_load(const ms_dir_io *,ms_directory *,uint32_t *seq);
/* Commit inactive copy. Explicit initialize=1 authorizes writing a first
 * empty/new directory when neither copy is valid. Old data is not erased.
 * All writes must be serialized with audio and other flash operations. */
int ms_directory_commit(const ms_dir_io *,const ms_directory *,unsigned initialize,uint32_t *seq);
/* MSD5: first/count expressed in 16-byte allocation units.
 * Separate entry points deliberately reject MSD4 records. */
int ms_directory_valid_compact(const ms_directory *);
int ms_directory_load_compact(const ms_dir_io *,ms_directory *,uint32_t *);
int ms_directory_commit_compact(const ms_dir_io *,const ms_directory *,unsigned initialize,uint32_t *);
#endif
