/* SPDX-License-Identifier: MIT */
#ifndef Z62_RAW12_CONFIG_H
#define Z62_RAW12_CONFIG_H
#include "user_config.h"
#include "resource_ids.h"

#define Z62_RAW12_CONFIG_KEY Z62_CFG_KEY_RAW12_ENABLE
#define Z62_RAW12_BIT_DEPTH_CONFIG_KEY Z62_CFG_KEY_RAW12_BIT_DEPTH
#define Z62_RAW12_VOLUME_CONFIG_KEY Z62_CFG_KEY_RAW12_VOLUME
#define Z62_RAW12_SUPPRESS_MOV_CONFIG_KEY Z62_CFG_KEY_RAW12_SUPPRESS_MOV
#define Z62_OPENGATE_CONFIG_KEY Z62_CFG_KEY_OPENGATE
#define Z62_RAW12_FILE_SEQ_CONFIG_KEY Z62_CFG_KEY_RAW12_FILE_SEQ

#ifndef Z62_WITH_OPENGATE
#define Z62_WITH_OPENGATE 0
#endif

static inline z62_u32 z62_raw12_volume_mode(void)
{
    z62_u32 mode=z62_user_config_get(Z62_RAW12_VOLUME_CONFIG_KEY,0u);
    return mode<=2u ? mode : 0u;
}

static inline z62_u32 z62_raw12_suppress_mov(void)
{
    return z62_user_config_get(Z62_RAW12_SUPPRESS_MOV_CONFIG_KEY,0u)!=0u;
}

static inline z62_u32 z62_opengate_kind(void)
{
#if Z62_WITH_OPENGATE
    z62_u32 value=z62_user_config_get(Z62_OPENGATE_CONFIG_KEY,0u);
    return value && value<=5u ? value : (value ? 1u : 0u);
#else
    return 0u;
#endif
}

static inline z62_u32 z62_opengate_mode(void)
{
    return z62_opengate_kind()!=0u;
}
#endif
