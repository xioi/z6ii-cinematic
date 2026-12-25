/* SPDX-License-Identifier: MIT */
#ifndef Z62_RAW10_H
#define Z62_RAW10_H
#include "z62.h"

static inline void z62_raw12_pair_to_10(unsigned char *row)
{
    z62_u32 first=row[0]|((row[1]&15u)<<8);
    z62_u32 second=(row[1]>>4)|(row[2]<<4);
    first>>=2;
    second>>=2;
    row[0]=(unsigned char)first;
    row[1]=(unsigned char)((first>>8)|((second&15u)<<4));
    row[2]=(unsigned char)(second>>4);
}
#endif
