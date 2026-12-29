/* SPDX-License-Identifier: MIT */
#ifndef Z62_RAW12_CONFIG_H
#define Z62_RAW12_CONFIG_H
#include "config_schema.h"

#define Z62_RAW12_CONFIG_KEY Z62_CFG_KEY_RAW12_ENABLE
#define Z62_RAW12_BIT_DEPTH_CONFIG_KEY Z62_CFG_KEY_RAW12_BIT_DEPTH
#define Z62_RAW12_VOLUME_CONFIG_KEY Z62_CFG_KEY_RAW12_VOLUME
#define Z62_RAW12_SUPPRESS_MOV_CONFIG_KEY Z62_CFG_KEY_RAW12_SUPPRESS_MOV
#define Z62_OPENGATE_CONFIG_KEY Z62_CFG_KEY_OPENGATE
#define Z62_RAW12_FILE_SEQ_CONFIG_KEY Z62_CFG_KEY_RAW12_FILE_SEQ
#define Z62_RAW12_ENABLE_DEFAULT Z62_CFG_DEFAULT_RAW12_ENABLE

#ifndef Z62_WITH_OPENGATE
#define Z62_WITH_OPENGATE 0
#endif

static inline z62_u32 z62_raw12_enabled(void)
{
    return z62_cfg_get_raw12_enable();
}

static inline z62_u32 z62_raw12_volume_mode(void)
{
    return z62_cfg_get_raw12_volume();
}

static inline z62_u32 z62_raw12_suppress_mov(void)
{
    return z62_cfg_get_raw12_suppress_mov();
}

static inline z62_u32 z62_opengate_kind(void)
{
#if Z62_WITH_OPENGATE
    return z62_cfg_get_opengate();
#else
    return 0u;
#endif
}

static inline z62_u32 z62_opengate_mode(void)
{
    return z62_opengate_kind()!=0u;
}
#endif
