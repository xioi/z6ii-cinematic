/* SPDX-License-Identifier: MIT */
#ifndef Z62_PLUGIN_H
#define Z62_PLUGIN_H
#include "z62.h"

/* Unified plugin entry convention.  feature_table.py generates
 * plugins/plugins.generated.h, which includes enabled plugin files and calls
 * these entries in boot order.  Entries return 0 on success; a nonzero value
 * becomes the z62_main boot error (plugins.generated.h adds any legacy error
 * base required by the boot sequence). */
#define Z62_PLUGIN_READY(name) \
    static __attribute__((unused)) z62_u32 z62_plugin_##name##_ready(const struct z62_api *api)
#define Z62_PLUGIN_INSTALL(name) \
    static __attribute__((unused)) z62_u32 z62_plugin_##name##_install(const struct z62_api *api)

#endif
