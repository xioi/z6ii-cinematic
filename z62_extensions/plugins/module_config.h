/* SPDX-License-Identifier: MIT */
#ifndef Z62_MODULE_CONFIG_H
#define Z62_MODULE_CONFIG_H
#include "menu.h"
#include "plugin.h"
#include "user_config.h"
#include "raw12_config.h"
#include "feature_labels.h"

#ifndef Z62_WITH_MODULE_CONFIG
#define Z62_WITH_MODULE_CONFIG 1
#endif
#ifndef Z62_WITH_LOADED_INDICATOR
#define Z62_WITH_LOADED_INDICATOR 1
#endif
#define MODULE_CONFIG_CALL(a,r,...) ((r (*)(__VA_ARGS__))(a))

#if Z62_WITH_MODULE_CONFIG && (Z62_RAW12_VIDEO || Z62_WITH_WAVEFORM || defined(Z62_BATTERY_PERCENT) || defined(Z62_FOCAL_LENGTH))
#include "native_menu.h"
#endif
#if Z62_RAW12_VIDEO
#include "exposure_index.h"
#endif
#if Z62_WITH_MODULE_CONFIG && (Z62_WITH_LOADED_INDICATOR || Z62_WITH_WAVEFORM)
#include "info_page.h"
#endif
#if Z62_RAW12_VIDEO && Z62_WITH_MODULE_CONFIG
#define MODULE_CONFIG_RAW_MENU_ROW (Z62_WITH_LOADED_INDICATOR ? 1u : 0u)
#endif

#if Z62_WITH_MODULE_CONFIG
static struct z62_menu_storage module_config_menu;
static z62_u32 module_config_installed;
#ifdef Z62_BATTERY_PERCENT
static z62_u32 battery_on, battery_row;
static struct z62_native_menu battery_page;

static z62_u32 battery_enabled(void)
{
    return __atomic_load_n(&battery_on,__ATOMIC_ACQUIRE);
}

static z62_u32 battery_apply(z62_u32 enabled)
{
    if(z62_cfg_set_battery_percent(enabled?1u:0u)!=Z62_USER_CONFIG_OK) return 1;
    __atomic_store_n(&battery_on,enabled?1u:0u,__ATOMIC_RELEASE);
    z62_menu_update_row_value(&module_config_menu,battery_row,enabled ? 0xd2u : 0xd1u);
    return 0;
}

static z62_u32 battery_off_select(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{ (void)a;(void)b;(void)c;(void)d;return battery_apply(0); }
static z62_u32 battery_on_select(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{ (void)a;(void)b;(void)c;(void)d;return battery_apply(1); }

static const struct z62_native_menu_item battery_items[]={
    {Z62_TEXT_SLOT_SHARED_OFF,Z62_ROW_ID_BATTERY_OFF,battery_off_select,0u},
    {Z62_TEXT_SLOT_SHARED_ON,Z62_ROW_ID_BATTERY_ON,battery_on_select,0u}
};

static z62_u32 battery_open(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{
    (void)a;(void)b;(void)c;(void)d;
    z62_menu_set_label_slot(Z62_TEXT_SLOT_SHARED_OFF,"Off");
    z62_menu_set_label_slot(Z62_TEXT_SLOT_SHARED_ON,"On");
    battery_page.selected=battery_enabled();
    return z62_native_menu_show(&battery_page);
}
#endif
#ifdef Z62_FOCAL_LENGTH
static z62_u32 focal_on, focal_row;
static struct z62_native_menu focal_page;

static z62_u32 focal_enabled(void)
{
    return __atomic_load_n(&focal_on,__ATOMIC_ACQUIRE);
}

static z62_u32 focal_apply(z62_u32 enabled)
{
    if(z62_cfg_set_focal_length(enabled?1u:0u)!=Z62_USER_CONFIG_OK) return 1;
    __atomic_store_n(&focal_on,enabled?1u:0u,__ATOMIC_RELEASE);
    z62_menu_update_row_value(&module_config_menu,focal_row,enabled ? 0xd2u : 0xd1u);
    return 0;
}

static z62_u32 focal_off_select(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{ (void)a;(void)b;(void)c;(void)d;return focal_apply(0); }
static z62_u32 focal_on_select(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{ (void)a;(void)b;(void)c;(void)d;return focal_apply(1); }

static const struct z62_native_menu_item focal_items[]={
    {Z62_TEXT_SLOT_SHARED_OFF,Z62_ROW_ID_FOCAL_OFF,focal_off_select,0u},
    {Z62_TEXT_SLOT_SHARED_ON,Z62_ROW_ID_FOCAL_ON,focal_on_select,0u}
};

static z62_u32 focal_open(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{
    (void)a;(void)b;(void)c;(void)d;
    z62_menu_set_label_slot(Z62_TEXT_SLOT_SHARED_OFF,"Off");
    z62_menu_set_label_slot(Z62_TEXT_SLOT_SHARED_ON,"On");
    focal_page.selected=focal_enabled();
    return z62_native_menu_show(&focal_page);
}
#endif
#if Z62_WITH_LOADED_INDICATOR
#define MODULE_CONFIG_INFO_VALUE_SLOT Z62_TEXT_SLOT_INFO_VALUE
static z62_u32 module_config_info_ready;
#endif
#if Z62_RAW12_VIDEO
static struct z62_native_menu module_config_raw_page;
static struct z62_native_menu module_config_raw_volume_page;
static struct z62_native_menu module_config_raw_mov_page;
static z62_u32 module_config_raw_ready;
static struct z62_native_menu module_config_ei_page;
static z62_u32 module_config_ei_ready;
static const char *const module_config_raw_volume_labels[3]={
    "ZRV card: Auto","ZRV card: A (CFB)","ZRV card: B (SD)"
};
static const char *const module_config_raw_mov_labels[2]={
    "Suppress MOV: Off","Suppress MOV: On"
};
#if Z62_RAW12_MENU_TEST
static z62_u32 module_config_raw_test_enabled=1;
static z62_u32 module_config_raw_test_volume=0;
static z62_u32 module_config_raw_test_suppress=0;
#endif
#endif
static z62_u32 module_config_task[8];
static _Alignas(4) unsigned char module_config_descriptor[28];

#if Z62_RAW12_VIDEO
static z62_u32 module_config_raw_enabled(void)
{
#if Z62_RAW12_MENU_TEST
    return module_config_raw_test_enabled;
#else
    return z62_raw12_enabled();
#endif
}

static z62_u32 module_config_raw_value(void)
{
    return module_config_raw_enabled() ? 0xd2u : 0xd1u;
}

static z62_u32 module_config_raw_apply(z62_u32 enabled)
{
#if Z62_RAW12_MENU_TEST
    module_config_raw_test_enabled=!!enabled;
    z62_u32 result=Z62_USER_CONFIG_OK;
#else
    const z62_u32 keys[2]={Z62_CFG_KEY_RAW12_ENABLE,Z62_CFG_KEY_RAW12_BIT_DEPTH};
    const z62_u32 values[2]={!!enabled,Z62_CFG_DEFAULT_RAW12_BIT_DEPTH};
    z62_u32 result=z62_user_config_set_many(keys,values,2);
#endif
    if(result!=Z62_USER_CONFIG_OK) return result;
    z62_menu_update_row_value(&module_config_menu,MODULE_CONFIG_RAW_MENU_ROW,
                             enabled ? 0xd2u : 0xd1u);
    return 0;
}

static z62_u32 module_config_raw_off(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{ (void)a;(void)b;(void)c;(void)d;return module_config_raw_apply(0); }
static z62_u32 module_config_raw_12(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{ (void)a;(void)b;(void)c;(void)d;return module_config_raw_apply(1); }

static z62_u32 module_config_raw_volume(void)
{
#if Z62_RAW12_MENU_TEST
    return module_config_raw_test_volume;
#else
    return z62_raw12_volume_mode();
#endif
}

static z62_u32 module_config_raw_suppress(void)
{
#if Z62_RAW12_MENU_TEST
    return module_config_raw_test_suppress;
#else
    return z62_raw12_suppress_mov() ? 1u : 0u;
#endif
}

static z62_u32 module_config_raw_show(struct z62_native_menu *page,z62_u32 selected)
{
    page->selected=selected;
    return z62_native_menu_show(page);
}

static z62_u32 module_config_raw_set_volume(z62_u32 mode)
{
    if(mode>2u) mode=0u;
#if Z62_RAW12_MENU_TEST
    module_config_raw_test_volume=mode;
    z62_u32 result=Z62_USER_CONFIG_OK;
#else
    z62_u32 result=z62_cfg_set_raw12_volume(mode);
#endif
    if(result!=Z62_USER_CONFIG_OK) return result;
    z62_menu_set_label_slot(Z62_TEXT_SLOT_RAW_VOLUME,module_config_raw_volume_labels[mode]);
#if Z62_WITH_MENU_LOCALE
    if(z62_labels_ready) module_config_raw_page.rows[2][0]=Z62_LABEL_CARD_AUTO+mode;
#endif
    return module_config_raw_show(&module_config_raw_page,2u);
}

static z62_u32 module_config_raw_set_suppress(z62_u32 suppress)
{
    suppress=suppress ? 1u : 0u;
#if Z62_RAW12_MENU_TEST
    module_config_raw_test_suppress=suppress;
    z62_u32 result=Z62_USER_CONFIG_OK;
#else
    z62_u32 result=z62_cfg_set_raw12_suppress_mov(suppress);
#endif
    if(result!=Z62_USER_CONFIG_OK) return result;
#ifdef Z62_MOVIE_SINK_H
    movie_sink_refresh();
#endif
    z62_menu_set_label_slot(Z62_TEXT_SLOT_RAW_SUPPRESS_MOV,module_config_raw_mov_labels[suppress]);
#if Z62_WITH_MENU_LOCALE
    if(z62_labels_ready) module_config_raw_page.rows[3][0]=Z62_LABEL_MOV_OFF+suppress;
#endif
    return module_config_raw_show(&module_config_raw_page,3u);
}

static z62_u32 module_config_raw_volume_option(z62_u32 mode)
{
    return module_config_raw_set_volume(mode);
}
static z62_u32 module_config_raw_volume_auto(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{ (void)a;(void)b;(void)c;(void)d;return module_config_raw_volume_option(0u); }
static z62_u32 module_config_raw_volume_a(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{ (void)a;(void)b;(void)c;(void)d;return module_config_raw_volume_option(1u); }
static z62_u32 module_config_raw_volume_b(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{ (void)a;(void)b;(void)c;(void)d;return module_config_raw_volume_option(2u); }
static z62_u32 module_config_raw_mov_off(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{ (void)a;(void)b;(void)c;(void)d;return module_config_raw_set_suppress(0u); }
static z62_u32 module_config_raw_mov_on(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{ (void)a;(void)b;(void)c;(void)d;return module_config_raw_set_suppress(1u); }

static z62_u32 module_config_raw_open_volume(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{
    (void)a;(void)b;(void)c;(void)d;
    return module_config_raw_show(&module_config_raw_volume_page,module_config_raw_volume());
}
static z62_u32 module_config_raw_open_mov(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{
    (void)a;(void)b;(void)c;(void)d;
    return module_config_raw_show(&module_config_raw_mov_page,module_config_raw_suppress());
}
static z62_u32 module_config_raw_back_volume(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{
    (void)a;(void)b;(void)c;(void)d;
    return module_config_raw_show(&module_config_raw_page,2u);
}
static z62_u32 module_config_raw_back_mov(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{
    (void)a;(void)b;(void)c;(void)d;
    return module_config_raw_show(&module_config_raw_page,3u);
}

static const struct z62_native_menu_item module_config_raw_items[]={
    {Z62_TEXT_SLOT_RAW_OFF,Z62_ROW_ID_RAW_OFF,module_config_raw_off,0u},
    {Z62_TEXT_SLOT_RAW_12BIT,Z62_ROW_ID_RAW_12BIT,module_config_raw_12,0u},
    {Z62_TEXT_SLOT_RAW_VOLUME,Z62_ROW_ID_RAW_VOLUME_OPEN,module_config_raw_open_volume,0x435u},
    {Z62_TEXT_SLOT_RAW_SUPPRESS_MOV,Z62_ROW_ID_RAW_SUPPRESS_OPEN,module_config_raw_open_mov,0x435u}
};
#define MODULE_CONFIG_RAW_ITEM_COUNT 4u

static const struct z62_native_menu_item module_config_raw_volume_items[]={
    {Z62_TEXT_SLOT_RAW_VOLUME_AUTO,Z62_ROW_ID_RAW_VOLUME_AUTO,module_config_raw_volume_auto,0x435u},
    {Z62_TEXT_SLOT_RAW_VOLUME_A,Z62_ROW_ID_RAW_VOLUME_A,module_config_raw_volume_a,0x435u},
    {Z62_TEXT_SLOT_RAW_VOLUME_B,Z62_ROW_ID_RAW_VOLUME_B,module_config_raw_volume_b,0x435u}
};

static const struct z62_native_menu_item module_config_raw_mov_items[]={
    {Z62_TEXT_SLOT_RAW_OFF,Z62_ROW_ID_RAW_SUPPRESS_OFF,module_config_raw_mov_off,0x435u},
    {Z62_TEXT_SLOT_RAW_SUPPRESS_ON,Z62_ROW_ID_RAW_SUPPRESS_ON,module_config_raw_mov_on,0x435u}
};

static z62_u32 module_config_open_raw(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{
    (void)a; (void)b; (void)c; (void)d;
    module_config_raw_page.selected=module_config_raw_enabled() ? 1u : 0u;
    return z62_native_menu_show(&module_config_raw_page);
}

#define MODULE_CONFIG_EI_ROW ((Z62_WITH_LOADED_INDICATOR ? 1u : 0u) + 1u + (Z62_WITH_WAVEFORM ? 1u : 0u))

static z62_u32 module_config_ei_label_base=100u;

static void module_config_ei_set_labels(z62_u32 base)
{
    static const char *const labels_100[7]={"EI 100","EI 125","EI 160","EI 200","EI 250","EI 320","EI 400"};
    static const char *const labels_800[7]={"EI 800","EI 1000","EI 1250","EI 1600","EI 2000","EI 2500","EI 3200"};
    const char *const *labels=base==800u ? labels_800 : labels_100;
    for(z62_u32 i=0;i<7u;++i) z62_menu_set_label_slot(Z62_TEXT_SLOT_EI_100+i,labels[i]);
    module_config_ei_label_base=base;
}

static void module_config_ei_refresh_labels(void)
{
    z62_u32 base=z62_ei_base_iso();
    if(base && base!=module_config_ei_label_base) module_config_ei_set_labels(base);
}

static z62_u32 module_config_ei_apply(z62_u32 step)
{
    if(z62_ei_set_step(step)) return 1;
    z62_menu_update_row_value(&module_config_menu,MODULE_CONFIG_EI_ROW,
                             step ? 0xd2u : 0xd1u);
    return 0;
}
static z62_u32 module_config_ei_off(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{ (void)a;(void)b;(void)c;(void)d;return module_config_ei_apply(0u); }
static z62_u32 module_config_ei_100(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{ (void)a;(void)b;(void)c;(void)d;return module_config_ei_apply(1u); }
static z62_u32 module_config_ei_125(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{ (void)a;(void)b;(void)c;(void)d;return module_config_ei_apply(2u); }
static z62_u32 module_config_ei_160(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{ (void)a;(void)b;(void)c;(void)d;return module_config_ei_apply(3u); }
static z62_u32 module_config_ei_200(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{ (void)a;(void)b;(void)c;(void)d;return module_config_ei_apply(4u); }
static z62_u32 module_config_ei_250(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{ (void)a;(void)b;(void)c;(void)d;return module_config_ei_apply(5u); }
static z62_u32 module_config_ei_320(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{ (void)a;(void)b;(void)c;(void)d;return module_config_ei_apply(6u); }
static z62_u32 module_config_ei_400(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{ (void)a;(void)b;(void)c;(void)d;return module_config_ei_apply(7u); }

static const struct z62_native_menu_item module_config_ei_items[]={
    {Z62_TEXT_SLOT_EI_OFF,Z62_ROW_ID_EI_OFF,module_config_ei_off,0u},
    {Z62_TEXT_SLOT_EI_100,Z62_ROW_ID_EI_100,module_config_ei_100,0u},
    {Z62_TEXT_SLOT_EI_125,Z62_ROW_ID_EI_125,module_config_ei_125,0u},
    {Z62_TEXT_SLOT_EI_160,Z62_ROW_ID_EI_160,module_config_ei_160,0u},
    {Z62_TEXT_SLOT_EI_200,Z62_ROW_ID_EI_200,module_config_ei_200,0u},
    {Z62_TEXT_SLOT_EI_250,Z62_ROW_ID_EI_250,module_config_ei_250,0u},
    {Z62_TEXT_SLOT_EI_320,Z62_ROW_ID_EI_320,module_config_ei_320,0u},
    {Z62_TEXT_SLOT_EI_400,Z62_ROW_ID_EI_400,module_config_ei_400,0u}
};

static z62_u32 module_config_ei_selected(void)
{
    return z62_ei_raw_step();
}

static z62_u32 module_config_open_ei(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{
    (void)a;(void)b;(void)c;(void)d;
    module_config_ei_page.selected=module_config_ei_selected();
    return z62_native_menu_show(&module_config_ei_page);
}

static z62_u32 module_config_ei_value(void)
{
    return z62_ei_raw_step() ? 0xd2u : 0xd1u;
}
#endif

#if Z62_WITH_WAVEFORM
z62_u32 histogram_photo_mode(void);
z62_u32 histogram_video_mode(void);
z62_u32 histogram_set_photo_mode(z62_u32 mode);
z62_u32 histogram_set_video_mode(z62_u32 mode);
z62_u32 histogram_sample_worker(void);
#define MODULE_CONFIG_HIST_OPT_HIST_SLOT Z62_TEXT_SLOT_HIST_HIST
#define MODULE_CONFIG_HIST_OPT_WAVE_SLOT Z62_TEXT_SLOT_HIST_WAVE
#define MODULE_CONFIG_HIST_OPT_RAW_SLOT Z62_TEXT_SLOT_HIST_RAW
#if Z62_WITH_MENU_LOCALE
#define MODULE_CONFIG_HIST_OPT_RAW_LOG_SLOT Z62_LABEL_RAW_LOG
#define MODULE_CONFIG_HIST_VIDEO_ITEM_COUNT (z62_labels_ready ? 5u : 4u)
#else
#define MODULE_CONFIG_HIST_OPT_RAW_LOG_SLOT Z62_NATIVE_TEXT_HIST_RAW_LOG
#define MODULE_CONFIG_HIST_VIDEO_ITEM_COUNT 5u
#endif
#define MODULE_CONFIG_HIST_OPT_RGB_SLOT Z62_TEXT_SLOT_HIST_RGB
#define MODULE_CONFIG_HIST_PHOTO_LABEL_SLOT Z62_TEXT_SLOT_HIST_PHOTO_LABEL
#define MODULE_CONFIG_HIST_PHOTO_VALUE_SLOT Z62_TEXT_SLOT_HIST_PHOTO_VALUE
#define MODULE_CONFIG_HIST_VIDEO_LABEL_SLOT Z62_TEXT_SLOT_HIST_VIDEO_LABEL
#define MODULE_CONFIG_HIST_VIDEO_VALUE_SLOT Z62_TEXT_SLOT_HIST_VIDEO_VALUE
#define MODULE_CONFIG_PHOTO_HEADER Z62_HOOK_PHOTO_MENU
#define MODULE_CONFIG_PHOTO_PAGE_ID 0x0046u
#define MODULE_CONFIG_PHOTO_STOCK_ROWS 36u
#define MODULE_CONFIG_PHOTO_EVENTS 107u
#define MODULE_CONFIG_PHOTO_ROW MODULE_CONFIG_PHOTO_STOCK_ROWS
#define MODULE_CONFIG_MOVIE_HEADER Z62_HOOK_MOVIE_MENU
#define MODULE_CONFIG_MOVIE_PAGE_ID 0x00fdu
#define MODULE_CONFIG_MOVIE_STOCK_ROWS 29u
#define MODULE_CONFIG_MOVIE_EVENTS 56u
#define MODULE_CONFIG_MOVIE_ROW MODULE_CONFIG_MOVIE_STOCK_ROWS
static struct z62_native_menu module_config_hist_photo_page;
static struct z62_native_menu module_config_hist_video_page;
static z62_u32 module_config_hist_ready;
static z62_u32 module_config_menus_ready;
static z62_u32 module_config_photo_rows[MODULE_CONFIG_PHOTO_STOCK_ROWS+1u][7];
static z62_u32 module_config_photo_maps[MODULE_CONFIG_PHOTO_STOCK_ROWS+1u];
static z62_u32 module_config_photo_events[MODULE_CONFIG_PHOTO_EVENTS][4];
static z62_u32 module_config_movie_rows[MODULE_CONFIG_MOVIE_STOCK_ROWS+1u][7];
static z62_u32 module_config_movie_maps[MODULE_CONFIG_MOVIE_STOCK_ROWS+1u];
static z62_u32 module_config_movie_events[MODULE_CONFIG_MOVIE_EVENTS][4];

static const char *module_config_hist_text(z62_u32 mode)
{
    return mode==4u ? "LOG" : mode==3u ? "LIN" :
           mode==2u ? "RGB" : mode==1u ? "WAVE" : "HIST";
}

static z62_u32 module_config_menu_parent(z62_u32 page_id,z62_u32 header)
{
    z62_u32 page=((z62_u32 (*)(z62_u32,z62_u32))Z62_SETUP_PAGE_FIND)(2u,page_id);
    if(!page || *(volatile z62_u32 *)page!=((page_id<<16)|2u) ||
       *(volatile z62_u32 *)(page+0x28u)!=header) return 0u;
    return page;
}

static void module_config_hist_refresh_values(void)
{
    static z62_u32 photo_shown=0xffffffffu,video_shown=0xffffffffu;
    z62_u32 photo=histogram_photo_mode(),video=histogram_video_mode();
    if(photo!=photo_shown) {
        photo_shown=photo;
        z62_menu_dynamic_label(module_config_hist_text(photo),
                               MODULE_CONFIG_HIST_PHOTO_VALUE_SLOT,2u);
        z62_menu_update_page_row_value(MODULE_CONFIG_PHOTO_PAGE_ID,MODULE_CONFIG_PHOTO_ROW,
                                       MODULE_CONFIG_HIST_PHOTO_VALUE_SLOT);
    }
    if(video!=video_shown) {
        video_shown=video;
        z62_menu_dynamic_label(module_config_hist_text(video),
                               MODULE_CONFIG_HIST_VIDEO_VALUE_SLOT,2u);
        z62_menu_update_page_row_value(MODULE_CONFIG_MOVIE_PAGE_ID,MODULE_CONFIG_MOVIE_ROW,
                                       MODULE_CONFIG_HIST_VIDEO_VALUE_SLOT);
    }
}

static z62_u32 module_config_hist_apply_photo(z62_u32 mode)
{
    if(histogram_set_photo_mode(mode)) return 1;
    module_config_hist_refresh_values();
    return 0;
}
static z62_u32 module_config_hist_apply_video(z62_u32 mode)
{
    if(histogram_set_video_mode(mode)) return 1;
    module_config_hist_refresh_values();
    return 0;
}
static z62_u32 module_config_hist_photo_hist(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{ (void)a;(void)b;(void)c;(void)d;return module_config_hist_apply_photo(0u); }
static z62_u32 module_config_hist_photo_wave(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{ (void)a;(void)b;(void)c;(void)d;return module_config_hist_apply_photo(1u); }
static z62_u32 module_config_hist_photo_rgb(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{ (void)a;(void)b;(void)c;(void)d;return module_config_hist_apply_photo(2u); }
static z62_u32 module_config_hist_video_hist(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{ (void)a;(void)b;(void)c;(void)d;return module_config_hist_apply_video(0u); }
static z62_u32 module_config_hist_video_wave(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{ (void)a;(void)b;(void)c;(void)d;return module_config_hist_apply_video(1u); }
static z62_u32 module_config_hist_video_rgb(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{ (void)a;(void)b;(void)c;(void)d;return module_config_hist_apply_video(2u); }
static z62_u32 module_config_hist_video_raw(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{ (void)a;(void)b;(void)c;(void)d;return module_config_hist_apply_video(3u); }
static z62_u32 module_config_hist_video_raw_log(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{ (void)a;(void)b;(void)c;(void)d;return module_config_hist_apply_video(4u); }

static const struct z62_native_menu_item module_config_hist_photo_items[]={
    {MODULE_CONFIG_HIST_OPT_HIST_SLOT,Z62_ROW_ID_HIST_OPT_HIST,module_config_hist_photo_hist,0u},
    {MODULE_CONFIG_HIST_OPT_WAVE_SLOT,Z62_ROW_ID_HIST_OPT_WAVE,module_config_hist_photo_wave,0u},
    {MODULE_CONFIG_HIST_OPT_RGB_SLOT,Z62_ROW_ID_HIST_PHOTO_RGB,module_config_hist_photo_rgb,0u}
};
static const struct z62_native_menu_item module_config_hist_video_items[]={
    {MODULE_CONFIG_HIST_OPT_HIST_SLOT,Z62_ROW_ID_HIST_VIDEO_HIST,module_config_hist_video_hist,0u},
    {MODULE_CONFIG_HIST_OPT_WAVE_SLOT,Z62_ROW_ID_HIST_VIDEO_WAVE,module_config_hist_video_wave,0u},
    {MODULE_CONFIG_HIST_OPT_RGB_SLOT,Z62_ROW_ID_HIST_VIDEO_RGB,module_config_hist_video_rgb,0u},
    {MODULE_CONFIG_HIST_OPT_RAW_SLOT,Z62_ROW_ID_HIST_VIDEO_RAW,module_config_hist_video_raw,0u},
    {MODULE_CONFIG_HIST_OPT_RAW_LOG_SLOT,Z62_ROW_ID_HIST_VIDEO_RAW_LOG,module_config_hist_video_raw_log,0u}
};

static z62_u32 module_config_open_hist_photo(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{
    (void)a;(void)b;(void)c;(void)d;
    z62_u32 parent=module_config_menu_parent(MODULE_CONFIG_PHOTO_PAGE_ID,MODULE_CONFIG_PHOTO_HEADER);
    if(!parent) return 1;
    module_config_hist_refresh_values();
    module_config_hist_photo_page.selected=histogram_photo_mode();
    return z62_native_menu_show_parent(&module_config_hist_photo_page,parent);
}

static z62_u32 module_config_open_hist_video(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{
    (void)a;(void)b;(void)c;(void)d;
    z62_u32 parent=module_config_menu_parent(MODULE_CONFIG_MOVIE_PAGE_ID,MODULE_CONFIG_MOVIE_HEADER);
    if(!parent) return 1;
    module_config_hist_refresh_values();
#if Z62_WITH_MENU_LOCALE
    z62_u32 selected=histogram_video_mode();
    if(!z62_labels_ready && selected>3u) selected=3u;
    module_config_hist_video_page.selected=selected;
#else
    module_config_hist_video_page.selected=histogram_video_mode();
#endif
    return z62_native_menu_show_parent(&module_config_hist_video_page,parent);
}

static int module_config_menu_extend(volatile z62_u32 *header,
                                     z62_u32 rows_addr,z62_u32 maps_addr,
                                     z62_u32 stock_rows,z62_u32 events_count,
                                     z62_u32 (*rows)[7],z62_u32 *maps,z62_u32 (*events)[4],
                                     z62_u32 label_slot,z62_u32 value_slot,
                                     z62_u32 row_id,z62_menu_callback open)
{
    if(header[3]==(z62_u32)rows && header[4]==(z62_u32)maps &&
       header[5]==0x80000u+stock_rows+1u) return 0;
    if(header[0]!=0x1003u || header[1]!=0x1188268cu ||
       header[3]!=rows_addr || header[4]!=maps_addr ||
       header[5]!=0x80000u+stock_rows) return 1;
    const volatile z62_u32 *src_rows=(const volatile z62_u32 *)rows_addr;
    const volatile z62_u32 *src_maps=(const volatile z62_u32 *)maps_addr;
    z62_u32 last_map=src_maps[stock_rows-1u];
    if(last_map<0x11000000u || last_map>=0x12600000u ||
       *(const volatile z62_u32 *)(last_map+(events_count-1u)*16u)!=0x31bu) return 1;
    for(z62_u32 r=0;r<stock_rows;++r) {
        for(z62_u32 col=0;col<7u;++col) rows[r][col]=src_rows[r*7u+col];
        maps[r]=src_maps[r];
    }
    for(z62_u32 col=0;col<7u;++col) rows[stock_rows][col]=src_rows[(stock_rows-1u)*7u+col];
    rows[stock_rows][0]=label_slot;
    rows[stock_rows][1]=0xffffu;
    rows[stock_rows][2]=0xffffu;
    rows[stock_rows][4]=0x1201u|Z62_MENU_ROW_VALUE_FLAG;
    rows[stock_rows][5]=value_slot;
    rows[stock_rows][6]=row_id;
    const volatile z62_u32 *src_events=(const volatile z62_u32 *)last_map;
    for(z62_u32 i=0;i<events_count;++i) {
        z62_u32 ev=src_events[i*4u],fn=src_events[i*4u+1u];
        z62_u32 pred=src_events[i*4u+2u],dest=src_events[i*4u+3u];
        if(ev==0x258u||ev==0x25du||ev==0x27eu) {
            fn=(z62_u32)open; pred=0u; dest=0x435u;
        } else if(fn!=0x1063e0c1u && fn!=0x1063e0cdu && fn!=0x1063e0d9u &&
                  fn!=0x1063e0ddu && fn!=0x1063e0dfu && fn!=0x1063e105u) {
            fn=0u; pred=0u; dest=dest==0x436u ? 0x436u : 0x435u;
        }
        events[i][0]=ev; events[i][1]=fn; events[i][2]=pred; events[i][3]=dest;
    }
    maps[stock_rows]=(z62_u32)events;
    __asm__ volatile("dmb sy" ::: "memory");
    header[3]=(z62_u32)rows;
    header[4]=(z62_u32)maps;
    __asm__ volatile("dmb sy" ::: "memory");
    header[5]=0x80000u+stock_rows+1u;
    __asm__ volatile("dmb sy" ::: "memory");
    return 0;
}

static int module_config_menus_prepare(void)
{
    if(module_config_menu_extend((volatile z62_u32 *)MODULE_CONFIG_PHOTO_HEADER,
                                 0x1182680cu,0x11878a58u,
                                 MODULE_CONFIG_PHOTO_STOCK_ROWS,MODULE_CONFIG_PHOTO_EVENTS,
                                 module_config_photo_rows,module_config_photo_maps,
                                 module_config_photo_events,
                                 MODULE_CONFIG_HIST_PHOTO_LABEL_SLOT,
                                 MODULE_CONFIG_HIST_PHOTO_VALUE_SLOT,
                                 Z62_ROW_ID_HIST_PHOTO_ROW,module_config_open_hist_photo)) return 1;
    if(module_config_menu_extend((volatile z62_u32 *)MODULE_CONFIG_MOVIE_HEADER,
                                 0x1176bf4cu,0x1178f390u,
                                 MODULE_CONFIG_MOVIE_STOCK_ROWS,MODULE_CONFIG_MOVIE_EVENTS,
                                 module_config_movie_rows,module_config_movie_maps,
                                 module_config_movie_events,
                                 MODULE_CONFIG_HIST_VIDEO_LABEL_SLOT,
                                 MODULE_CONFIG_HIST_VIDEO_VALUE_SLOT,
                                 Z62_ROW_ID_HIST_VIDEO_ROW,module_config_open_hist_video)) return 1;
#if Z62_WITH_MENU_LOCALE
    if(z62_labels_ready) {
        z62_localize_row(module_config_photo_rows[MODULE_CONFIG_PHOTO_ROW],Z62_LABEL_HIST);
        z62_localize_row(module_config_movie_rows[MODULE_CONFIG_MOVIE_ROW],Z62_LABEL_HIST);
    }
#endif
    return 0;
}

z62_u32 framing_guide_mode(void);
z62_u32 framing_guide_set_mode(z62_u32 mode);
#define MODULE_CONFIG_FRAME_GUIDE_ROW ((Z62_WITH_LOADED_INDICATOR ? 1u : 0u) + 1u)
static struct z62_native_menu module_config_guide_page;
static z62_u32 module_config_guide_ready;

static z62_u32 module_config_guide_apply(z62_u32 mode)
{
    if (framing_guide_set_mode(mode)) return 1;
    z62_menu_update_row_value(&module_config_menu,MODULE_CONFIG_FRAME_GUIDE_ROW,
                             mode ? 0xd2u : 0xd1u);
    return 0;
}
static z62_u32 module_config_guide_off(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{ (void)a;(void)b;(void)c;(void)d;return module_config_guide_apply(0); }
static z62_u32 module_config_guide_235(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{ (void)a;(void)b;(void)c;(void)d;return module_config_guide_apply(1); }
static z62_u32 module_config_guide_43(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{ (void)a;(void)b;(void)c;(void)d;return module_config_guide_apply(2); }
static z62_u32 module_config_guide_31(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{ (void)a;(void)b;(void)c;(void)d;return module_config_guide_apply(3); }
static z62_u32 module_config_guide_11(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{ (void)a;(void)b;(void)c;(void)d;return module_config_guide_apply(4); }
static z62_u32 module_config_guide_21(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{ (void)a;(void)b;(void)c;(void)d;return module_config_guide_apply(5); }

static const struct z62_native_menu_item module_config_guide_items[]={
    {Z62_TEXT_SLOT_GUIDE_OFF,Z62_ROW_ID_GUIDE_OFF,module_config_guide_off,0u},
    {Z62_TEXT_SLOT_GUIDE_11,Z62_ROW_ID_GUIDE_11,module_config_guide_11,0u},
    {Z62_TEXT_SLOT_GUIDE_43,Z62_ROW_ID_GUIDE_43,module_config_guide_43,0u},
    {Z62_TEXT_SLOT_GUIDE_21,Z62_ROW_ID_GUIDE_21,module_config_guide_21,0u},
    {Z62_TEXT_SLOT_GUIDE_235,Z62_ROW_ID_GUIDE_235,module_config_guide_235,0u},
    {Z62_TEXT_SLOT_GUIDE_31,Z62_ROW_ID_GUIDE_31,module_config_guide_31,0u}
};

static z62_u32 module_config_guide_selected(void)
{
    switch(framing_guide_mode()) {
    case 1u: return 4u;
    case 2u: return 2u;
    case 3u: return 5u;
    case 4u: return 1u;
    case 5u: return 3u;
    default: return 0u;
    }
}

static void module_config_guide_labels_write(void)
{
    z62_menu_set_label_slot(Z62_TEXT_SLOT_GUIDE_OFF,"Off");
    z62_menu_set_label_slot(Z62_TEXT_SLOT_GUIDE_11,"1:1");
    z62_menu_set_label_slot(Z62_TEXT_SLOT_GUIDE_43,"4:3");
    z62_menu_set_label_slot(Z62_TEXT_SLOT_GUIDE_21,"2:1");
    z62_menu_set_label_slot(Z62_TEXT_SLOT_GUIDE_235,"2.35:1");
    z62_menu_set_label_slot(Z62_TEXT_SLOT_GUIDE_31,"3:1");
}

static z62_u32 module_config_open_guide(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{
    (void)a;(void)b;(void)c;(void)d;
    module_config_guide_labels_write();
    module_config_guide_page.selected=module_config_guide_selected();
    return z62_native_menu_show(&module_config_guide_page);
}

static z62_u32 module_config_guide_value(void)
{
    return framing_guide_mode()!=0u ? 0xd2u : 0xd1u;
}
#endif

#if !Z62_RAW12_VIDEO
static z62_u32 module_config_callback(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{
    (void)a; (void)b; (void)c; (void)d;
    return 0;
}
#endif

#if Z62_WITH_MENU_LOCALE
/* Switch every localized row from its ASCII fallback slot to the native
 * catalog ID once the label table is published. */
static void module_config_localize(void)
{
    if(!z62_labels_ready) return;
#if Z62_RAW12_VIDEO
    z62_localize_row(module_config_menu.rows[MODULE_CONFIG_RAW_MENU_ROW],Z62_LABEL_RAW);
    z62_localize_row(module_config_menu.rows[MODULE_CONFIG_EI_ROW],Z62_LABEL_EI);
    z62_localize_row(module_config_raw_page.rows[0],Z62_LABEL_OFF);
    z62_localize_row(module_config_raw_page.rows[2],Z62_LABEL_CARD_AUTO+module_config_raw_volume());
    z62_localize_row(module_config_raw_page.rows[3],Z62_LABEL_MOV_OFF+module_config_raw_suppress());
    z62_localize_row(module_config_raw_volume_page.rows[0],Z62_LABEL_AUTO);
    z62_localize_row(module_config_raw_mov_page.rows[0],Z62_LABEL_OFF);
    z62_localize_row(module_config_raw_mov_page.rows[1],Z62_LABEL_ON);
    z62_localize_row(module_config_ei_page.rows[0],Z62_LABEL_OFF);
#endif
#if Z62_WITH_WAVEFORM
    z62_localize_row(module_config_menu.rows[MODULE_CONFIG_FRAME_GUIDE_ROW],Z62_LABEL_GUIDE);
    z62_localize_row(module_config_guide_page.rows[0],Z62_LABEL_OFF);
#endif
#ifdef Z62_BATTERY_PERCENT
    z62_localize_row(module_config_menu.rows[battery_row],Z62_LABEL_BATTERY);
    z62_localize_row(battery_page.rows[0],Z62_LABEL_OFF);
    z62_localize_row(battery_page.rows[1],Z62_LABEL_ON);
#endif
#ifdef Z62_FOCAL_LENGTH
    z62_localize_row(module_config_menu.rows[focal_row],Z62_LABEL_FOCAL);
    z62_localize_row(focal_page.rows[0],Z62_LABEL_OFF);
    z62_localize_row(focal_page.rows[1],Z62_LABEL_ON);
#endif
}
#endif

static void module_config_worker(void *ignored)
{
    (void)ignored;
    for(;;) {
        if(!module_config_installed) {
#if Z62_RAW12_VIDEO
            if(!module_config_raw_ready) {
                z62_menu_set_label_slot(Z62_TEXT_SLOT_RAW_OFF,"Off");
                z62_menu_set_label_slot(Z62_TEXT_SLOT_RAW_12BIT,"12-bit");
                z62_menu_set_label_slot(Z62_TEXT_SLOT_RAW_VOLUME,
                                        module_config_raw_volume_labels[module_config_raw_volume()]);
                z62_menu_set_label_slot(Z62_TEXT_SLOT_RAW_SUPPRESS_MOV,
                                        module_config_raw_mov_labels[module_config_raw_suppress()]);
                z62_menu_set_label_slot(Z62_TEXT_SLOT_RAW_VOLUME_AUTO,"Auto");
                z62_menu_set_label_slot(Z62_TEXT_SLOT_RAW_VOLUME_A,"A (CFB)");
                z62_menu_set_label_slot(Z62_TEXT_SLOT_RAW_VOLUME_B,"B (SD)");
                z62_menu_set_label_slot(Z62_TEXT_SLOT_RAW_SUPPRESS_ON,"On");
            }
            if(!module_config_raw_ready &&
               (z62_native_menu_prepare(&module_config_raw_page,0,
                                        module_config_raw_items,MODULE_CONFIG_RAW_ITEM_COUNT) ||
                z62_native_menu_prepare(&module_config_raw_volume_page,0,
                                        module_config_raw_volume_items,3) ||
                z62_native_menu_prepare(&module_config_raw_mov_page,0,
                                        module_config_raw_mov_items,2))) {
                MODULE_CONFIG_CALL(0x103dec95u,void,z62_u32)(10u);
                continue;
            }
            if(!module_config_raw_ready) {
                z62_native_menu_bind_back(&module_config_raw_volume_page,
                                          module_config_raw_back_volume);
                z62_native_menu_bind_back(&module_config_raw_mov_page,
                                          module_config_raw_back_mov);
            }
            module_config_raw_ready=1;
            if(!module_config_ei_ready) {
                z62_menu_set_label_slot(Z62_TEXT_SLOT_EI_OFF,"Off");
                module_config_ei_set_labels(z62_ei_base_iso()==800u ? 800u : 100u);
            }
            if(!module_config_ei_ready &&
               z62_native_menu_prepare(&module_config_ei_page,0,
                                       module_config_ei_items,8)) {
                MODULE_CONFIG_CALL(0x103dec95u,void,z62_u32)(10u);
                continue;
            }
            module_config_ei_ready=1;
#endif
#if Z62_WITH_WAVEFORM
#if !Z62_WITH_MENU_LOCALE
            if(!module_config_hist_ready && z62_info_locale_ensure()) {
                MODULE_CONFIG_CALL(0x103dec95u,void,z62_u32)(10u);
                continue;
            }
#endif
            if(!module_config_hist_ready) {
                z62_menu_dynamic_label("HIST",MODULE_CONFIG_HIST_OPT_HIST_SLOT,0u);
                z62_menu_dynamic_label("WAVE",MODULE_CONFIG_HIST_OPT_WAVE_SLOT,0u);
                z62_menu_dynamic_label("RGB",MODULE_CONFIG_HIST_OPT_RGB_SLOT,0u);
                z62_menu_dynamic_label("RAW LIN(REC)",MODULE_CONFIG_HIST_OPT_RAW_SLOT,0u);
                z62_menu_dynamic_label("Histogram display",MODULE_CONFIG_HIST_PHOTO_LABEL_SLOT,0u);
                z62_menu_dynamic_label("Histogram display",MODULE_CONFIG_HIST_VIDEO_LABEL_SLOT,0u);
            }
            if(!module_config_hist_ready &&
               (z62_native_menu_prepare(&module_config_hist_photo_page,0,
                                        module_config_hist_photo_items,3) ||
                z62_native_menu_prepare(&module_config_hist_video_page,0,
                                        module_config_hist_video_items,MODULE_CONFIG_HIST_VIDEO_ITEM_COUNT))) {
                MODULE_CONFIG_CALL(0x103dec95u,void,z62_u32)(10u);
                continue;
            }
            module_config_hist_ready=1;
            /* The guide labels share dynamic slots 10-14 with the OpenGate
             * movie-size rows. Write them only when the guide page opens
             * (module_config_open_guide) so a cold boot into the movie-size
             * page keeps the OpenGate labels prepared at boot. */
            if(!module_config_guide_ready &&
               z62_native_menu_prepare(&module_config_guide_page,0,
                                       module_config_guide_items,6)) {
                MODULE_CONFIG_CALL(0x103dec95u,void,z62_u32)(10u);
                continue;
            }
            module_config_guide_ready=1;
#endif
#ifdef Z62_BATTERY_PERCENT
            if(!battery_page.ready && z62_native_menu_prepare(&battery_page,0,battery_items,2)) {
                MODULE_CONFIG_CALL(0x103dec95u,void,z62_u32)(10u);
                continue;
            }
            __atomic_store_n(&battery_on,z62_cfg_get_battery_percent()!=0u,__ATOMIC_RELEASE);
#endif
#ifdef Z62_FOCAL_LENGTH
            if(!focal_page.ready && z62_native_menu_prepare(&focal_page,0,focal_items,2)) {
                MODULE_CONFIG_CALL(0x103dec95u,void,z62_u32)(10u);
                continue;
            }
            __atomic_store_n(&focal_on,z62_cfg_get_focal_length()!=0u,__ATOMIC_RELEASE);
#endif
#if Z62_WITH_LOADED_INDICATOR
            if(!module_config_info_ready) {
                z62_menu_dynamic_label("INFO",MODULE_CONFIG_INFO_VALUE_SLOT,2u);
#if Z62_WITH_MENU_LOCALE
                /* Without the label table the INFO page has no text IDs; keep
                 * the rest of the root menu available instead of retrying. */
                if(z62_labels_ready && z62_info_page_prepare()) {
#else
                if(z62_info_page_prepare()) {
#endif
                    MODULE_CONFIG_CALL(0x103dec95u,void,z62_u32)(10u);
                    continue;
                }
                module_config_info_ready=1;
            }
#endif
            struct z62_menu_row rows[Z62_MENU_EXTRA_ROWS];
            z62_u32 count=0;
#if Z62_WITH_LOADED_INDICATOR
            rows[count++]=(struct z62_menu_row){"hacked by imjiong",z62_info_page_open,0xd7,MODULE_CONFIG_INFO_VALUE_SLOT};
#endif
#if Z62_RAW12_VIDEO
            rows[count++]=(struct z62_menu_row){"RAW video recording",module_config_open_raw,module_config_raw_value(),0u};
#else
            rows[count++]=(struct z62_menu_row){"Module config: ready",module_config_callback,0xd7,0u};
#endif
#if Z62_WITH_WAVEFORM
            rows[count++]=(struct z62_menu_row){"Framing guide",module_config_open_guide,module_config_guide_value(),0u};
#endif
#if Z62_RAW12_VIDEO
            rows[count++]=(struct z62_menu_row){"Exposure index",module_config_open_ei,module_config_ei_value(),0u};
#endif
#ifdef Z62_BATTERY_PERCENT
            battery_row=count;
            rows[count++]=(struct z62_menu_row){"Battery percent",battery_open,battery_enabled()?0xd2u:0xd1u,0u};
#endif
#ifdef Z62_FOCAL_LENGTH
            focal_row=count;
            rows[count++]=(struct z62_menu_row){"Focal length",focal_open,focal_enabled()?0xd2u:0xd1u,0u};
#endif
            if(!z62_menu_prepare_rows(&module_config_menu,rows,count)) {
#if Z62_WITH_MENU_LOCALE
                module_config_localize();
#endif
                z62_menu_publish_rows(&module_config_menu,count);
                module_config_installed=1;
            }
        }
#if Z62_RAW12_VIDEO
        if(module_config_installed) {
            module_config_ei_refresh_labels();
            z62_u32 value=module_config_raw_value();
            if(module_config_menu.rows[MODULE_CONFIG_RAW_MENU_ROW][5]!=value)
                z62_menu_update_row_value(&module_config_menu,MODULE_CONFIG_RAW_MENU_ROW,value);
            z62_u32 ei=module_config_ei_value();
            if(module_config_menu.rows[MODULE_CONFIG_EI_ROW][5]!=ei)
                z62_menu_update_row_value(&module_config_menu,MODULE_CONFIG_EI_ROW,ei);
        }
#endif
#if Z62_WITH_WAVEFORM
        if(!module_config_menus_ready &&
           module_config_menu_parent(MODULE_CONFIG_PHOTO_PAGE_ID,MODULE_CONFIG_PHOTO_HEADER) &&
           module_config_menu_parent(MODULE_CONFIG_MOVIE_PAGE_ID,MODULE_CONFIG_MOVIE_HEADER) &&
           !module_config_menus_prepare())
            module_config_menus_ready=1;
        if(module_config_installed) {
            module_config_hist_refresh_values();
            z62_u32 guide=module_config_guide_value();
            if(module_config_menu.rows[MODULE_CONFIG_FRAME_GUIDE_ROW][5]!=guide)
                z62_menu_update_row_value(&module_config_menu,MODULE_CONFIG_FRAME_GUIDE_ROW,guide);
        }
#endif
#if Z62_WITH_LOADED_INDICATOR
        if(module_config_installed) z62_info_paint();
#endif
        z62_u32 delay_ticks=module_config_installed ? 100u : 10u;
#if Z62_WITH_WAVEFORM
        if (module_config_installed) delay_ticks=histogram_sample_worker();
#endif
        MODULE_CONFIG_CALL(0x103dec95u,void,z62_u32)(delay_ticks);
    }
}

static z62_u32 module_config_install(void)
{
#if !Z62_RAW12_MENU_TEST
    z62_user_config_load();
#endif

    const unsigned char *original=(const unsigned char *)MODULE_CONFIG_CALL(0x103d655bu,z62_u32,z62_u32)(0x10005u);
    for(z62_u32 i=0;i<28u;++i) module_config_descriptor[i]=original[i];
    module_config_descriptor[0]=1;
    *(z62_u32 *)(module_config_descriptor+8)=8192;
    *(unsigned short *)(module_config_descriptor+26)=0;
    MODULE_CONFIG_CALL(0x103debc7u,int,void *,void (*)(void *),void *)(module_config_task,module_config_worker,module_config_descriptor);
    if((int)module_config_task[0]<=0) return 1;
    if(MODULE_CONFIG_CALL(0x1035c987u,int,void *)(module_config_task)) return 2;
    return 0;
}

Z62_PLUGIN_INSTALL(module_config)
{
    (void)api;
    (void)module_config_install();
    return 0u;
}
#endif
#endif
