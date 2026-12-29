/* SPDX-License-Identifier: MIT
 * Experimental / untested on camera; treat as unstable.
 */
#ifndef Z62_TIMECODE_H
#define Z62_TIMECODE_H
#include "z62.h"

#define Z62_TIMECODE_MAGIC 0x3143545au
#define Z62_TIMECODE_VERSION 1u
#define Z62_TIMECODE_HEADER_WORD 34u
#define Z62_TIMECODE_HEADER_WORDS 8u
#define Z62_TIMECODE_FLAG_DROP_FRAME 1u
#define Z62_TIMECODE_TIME_BASE 0xc1810604u
#define Z62_TIMECODE_SECONDS_OFFSET 0x28u
#define Z62_TIMECODE_ZONE_OFFSET 0x30u
#define Z62_TIMECODE_DST_OFFSET 0x34u

struct z62_timecode {
    z62_u32 hours,minutes,seconds,frames,drop_frame;
};

static inline z62_u32 z62_timecode_bcd(z62_u32 value)
{
    return ((value/10u)<<4)|(value%10u);
}

static inline void z62_timecode_rate(z62_u32 numerator,z62_u32 denominator,
                                     z62_u32 *nominal,z62_u32 *drop_frame)
{
    z62_u32 rate=numerator;
    if(denominator==1001u) rate=(numerator+500u)/1001u;
    if(!rate) rate=1u;
    *nominal=rate;
    *drop_frame=(denominator==1001u && (numerator==30000u || numerator==60000u)) ? 1u : 0u;
}

static inline z62_u32 z62_timecode_read_system(struct z62_timecode *tc,
                                               z62_u32 nominal,z62_u32 drop_frame)
{
    z62_u32 raw=*(volatile z62_u32 *)(Z62_TIMECODE_TIME_BASE+Z62_TIMECODE_SECONDS_OFFSET);
    if(!raw) return 0u;
    z62_u32 zone=*(volatile z62_u32 *)(Z62_TIMECODE_TIME_BASE+Z62_TIMECODE_ZONE_OFFSET);
    int offset_minutes=(int)(short)(zone&0xffffu);
    if(*(volatile z62_u32 *)(Z62_TIMECODE_TIME_BASE+Z62_TIMECODE_DST_OFFSET))
        offset_minutes+=60;
    int seconds=(int)(raw%86400u)+offset_minutes*60;
    seconds%=86400;
    if(seconds<0) seconds+=86400;
    tc->hours=(z62_u32)seconds/3600u;
    tc->minutes=((z62_u32)seconds/60u)%60u;
    tc->seconds=(z62_u32)seconds%60u;
    tc->frames=0u;
    if(drop_frame && tc->seconds==0u && (tc->minutes%10u)!=0u) {
        z62_u32 first=nominal/15u;
        if(first) tc->frames=first;
    }
    tc->drop_frame=drop_frame;
    return 1u;
}

static inline z62_u32 z62_timecode_header_record(z62_u32 *record,
                                                 z62_u32 fps_numerator,z62_u32 fps_denominator)
{
    z62_u32 nominal,drop;
    z62_timecode_rate(fps_numerator,fps_denominator,&nominal,&drop);
    struct z62_timecode tc;
    if(!z62_timecode_read_system(&tc,nominal,drop)) return 0u;
    record[0]=Z62_TIMECODE_MAGIC;
    record[1]=Z62_TIMECODE_VERSION;
    record[2]=tc.drop_frame;
    record[3]=z62_timecode_bcd(tc.frames)|
              (z62_timecode_bcd(tc.seconds)<<8)|
              (z62_timecode_bcd(tc.minutes)<<16)|
              (z62_timecode_bcd(tc.hours)<<24);
    for(z62_u32 i=4u;i<Z62_TIMECODE_HEADER_WORDS;++i) record[i]=0;
    return 1u;
}
#endif
