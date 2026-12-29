/* SPDX-License-Identifier: MIT */
#define Z62_GRID_WITH_PORTRAIT 1
#ifndef Z62_WITH_GRID
#define Z62_WITH_GRID 0
#endif
#ifndef Z62_GRID_2X2
#define Z62_GRID_2X2 0
#endif
#define Z62_PORTRAIT_TRACE 0
#define Z62_PORTRAIT_NO_MENU 1
#define Z62_DISABLE_HISTOGRAM 1
#ifndef Z62_WITH_MOVIE
#define Z62_WITH_MOVIE 1
#endif
#ifndef Z62_WITH_PORTRAIT
#define Z62_WITH_PORTRAIT 1
#endif
#ifndef Z62_WITH_MOVIE_ROTATION
#define Z62_WITH_MOVIE_ROTATION 0
#endif
#ifndef Z62_WITH_RAW12_HOOK_ONLY
#define Z62_WITH_RAW12_HOOK_ONLY 0
#endif
#ifndef Z62_WITH_WAVEFORM
#define Z62_WITH_WAVEFORM 0
#endif
#ifndef Z62_EVF_PORTRAIT
#define Z62_EVF_PORTRAIT Z62_WITH_PORTRAIT
#endif
#ifndef Z62_WITH_LOADED_INDICATOR
#define Z62_WITH_LOADED_INDICATOR 1
#endif
#ifndef Z62_WITH_MODULE_CONFIG
#define Z62_WITH_MODULE_CONFIG 1
#endif
#ifndef Z62_WITH_MENU_LOCALE
#define Z62_WITH_MENU_LOCALE 0
#endif
#ifndef Z62_MENU_PAGE_DIAG
#define Z62_MENU_PAGE_DIAG 0
#endif
#ifndef Z62_MENU_SNAPSHOT_DIAG
#define Z62_MENU_SNAPSHOT_DIAG 0
#endif
#ifndef Z62_MENU_SDK_TEST
#define Z62_MENU_SDK_TEST 0
#endif
#ifndef Z62_RAW12_MENU_TEST
#define Z62_RAW12_MENU_TEST 0
#endif
#ifndef Z62_RAW12_VIDEO
#define Z62_RAW12_VIDEO 0
#endif
#ifndef Z62_MENU_EXTRA_ROWS
#ifdef Z62_BATTERY_PERCENT
#define Z62_BATTERY_ROWS 1
#else
#define Z62_BATTERY_ROWS 0
#endif
#define Z62_MENU_EXTRA_ROWS ((Z62_WITH_WAVEFORM ? 3 : 2) + (Z62_RAW12_VIDEO ? 1 : 0) + Z62_BATTERY_ROWS + Z62_FOCAL_ROWS)
#endif

#include "plugins.generated.h"

z62_u32 z62_main(const struct z62_api *api)
{
    if (!api || api->abi!=Z62_ABI || api->target!=Z62_TARGET) return 1;
    z62_u32 result=z62_plugins_preconfig(api);
    if (result) return result;
    z62_user_config_load();
    result=z62_plugins_ready(api);
    if (result) return result;
    result=z62_plugins_init(api);
    if (result) return result;
    return z62_plugins_install(api);
}
