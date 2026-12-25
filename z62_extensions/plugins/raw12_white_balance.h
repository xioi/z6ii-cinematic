/* SPDX-License-Identifier: MIT */
#ifndef Z62_RAW12_WHITE_BALANCE_H
#define Z62_RAW12_WHITE_BALANCE_H
#include "z62.h"

#define Z62_WHITE_BALANCE_MAGIC 0x3142575au
#define Z62_WHITE_BALANCE_VERSION 1u
#define Z62_WHITE_BALANCE_HEADER_WORD 22u
#define Z62_WHITE_BALANCE_FRAME_WORD 8u

struct z62_white_balance {
    z62_u32 r,gr,gb,b;
};

static inline z62_u32 z62_white_balance_valid(const struct z62_white_balance *wb)
{
    return wb->r>=16u && wb->r<=4096u && wb->gr>=16u && wb->gr<=4096u &&
           wb->gb>=16u && wb->gb<=4096u && wb->b>=16u && wb->b<=4096u;
}

static inline z62_u32 z62_white_balance_from_regs(struct z62_white_balance *wb,z62_u32 first,z62_u32 second)
{
    wb->r=first>>16;
    wb->gr=first&0xffffu;
    wb->gb=second>>16;
    wb->b=second&0xffffu;
    return z62_white_balance_valid(wb);
}

static inline z62_u32 z62_white_balance_equal(const struct z62_white_balance *a,const struct z62_white_balance *b)
{
    return a->r==b->r && a->gr==b->gr && a->gb==b->gb && a->b==b->b;
}

static inline void z62_white_balance_write(z62_u32 *record,const struct z62_white_balance *wb)
{
    record[0]=Z62_WHITE_BALANCE_MAGIC;
    record[1]=Z62_WHITE_BALANCE_VERSION;
    record[2]=wb->r;
    record[3]=wb->gr;
    record[4]=wb->gb;
    record[5]=wb->b;
}
#endif
