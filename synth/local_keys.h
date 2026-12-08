/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef MS_LOCAL_KEYS_H
#define MS_LOCAL_KEYS_H
#include "pool.h"
enum { MS_LOCAL_KEYS=27, MS_LOCAL_ALL=0, MS_LOCAL_SELECTED=1 };
/* Zero is no owner, 1..128 store pitch+1. 108 bytes, no heap. */
typedef struct { uint8_t pitch[MS_LOCAL_KEYS][MS_TRACKS]; } ms_local_keys;
static inline unsigned ms_local_targets(unsigned mode,unsigned selected,unsigned unmuted)
{
    unsigned mask=unmuted&((1u<<MS_TRACKS)-1u);
    return mode==MS_LOCAL_SELECTED?(selected<MS_TRACKS?mask&(1u<<selected):0):mask;
}
static inline int ms_local_held(const ms_local_keys *s,unsigned track,unsigned note)
{
    if(track>=MS_TRACKS||note>127) return 0;
    for(unsigned k=0;k<MS_LOCAL_KEYS;++k) if(s->pitch[k][track]==note+1u) return 1;
    return 0;
}
static inline int ms_local_track_held(const ms_local_keys *s,unsigned track)
{
    if(track>=MS_TRACKS) return 0;
    for(unsigned k=0;k<MS_LOCAL_KEYS;++k) if(s->pitch[k][track]) return 1;
    return 0;
}
/* Caller checks overlapping MIDI ownership. Return whether this is the
 * first local owner; duplicate mapped pitches do not retrigger. */
static inline int ms_local_press(ms_local_keys *s,unsigned key,unsigned track,unsigned pitch)
{
    if(key>=MS_LOCAL_KEYS||track>=MS_TRACKS||pitch>127||s->pitch[key][track]) return 0;
    int first=!ms_local_held(s,track,pitch);
    s->pitch[key][track]=(uint8_t)(pitch+1u);
    return first;
}
/* Return original pitch only when the last local owner is released.
 * -1 means nothing to release, or a sibling key still owns the pitch. */
static inline int ms_local_release(ms_local_keys *s,unsigned key,unsigned track)
{
    if(key>=MS_LOCAL_KEYS||track>=MS_TRACKS||!s->pitch[key][track]) return -1;
    unsigned pitch=s->pitch[key][track]-1u;
    s->pitch[key][track]=0;
    return ms_local_held(s,track,pitch)?-1:(int)pitch;
}
static inline void ms_local_clear_track(ms_local_keys *s,unsigned track)
{
    if(track<MS_TRACKS) for(unsigned k=0;k<MS_LOCAL_KEYS;++k) s->pitch[k][track]=0;
}
#endif
