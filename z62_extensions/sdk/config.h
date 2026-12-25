/* SPDX-License-Identifier: MIT */
#ifndef Z62_CONFIG_H
#define Z62_CONFIG_H
#include "z62.h"
#include "wifi_regions.h"
#include "playback_filter_config.h"
#include "user_config.h"
#include "resource_ids.h"
#include "config_schema.h"

#define Z62_CFG_NO_GRID Z62_CFG_DEFAULT_PROFILE_GRID_STYLE
#define Z62_DISP_PAGES 4u
#define Z62_DISP_CHOICES 5u
#define Z62_DISP_ENABLED 47u
#define Z62_BATTERY_PERCENT_ON 64u
#define Z62_DISP_INFO_GROUPS 8u
#define Z62_DISP_INFO_ALL 255u
#define Z62_DISP_INFO_DETAIL 32u
#define Z62_DISP_INFO_FIELDS (Z62_DISP_INFO_ALL<<6)
enum { Z62_DISP_INFO=1u, Z62_DISP_GRID=2u, Z62_DISP_HISTOGRAM=4u,
       Z62_DISP_HORIZON=8u, Z62_DISP_ZEBRA=16u, Z62_DISP_CUSTOM=16u,
       Z62_DISP_INFORMATION=32u };
#define Z62_AF_SHORTCUT_BUTTONS 5u
#define Z62_AF_SHORTCUT_NATIVE_TARGETS 10u
#define Z62_AF_SHORTCUT_WIDE_TARGETS 12u
#define Z62_CFG_SUBJECT_TRACKING 3u
#define Z62_AF_SHORTCUT_TRACKING_TARGET (Z62_AF_SHORTCUT_NATIVE_TARGETS+Z62_CFG_SUBJECT_TRACKING)
#ifdef Z62_SUBJECT_TRACKING
#define Z62_AF_SHORTCUT_TARGETS Z62_AF_SHORTCUT_TRACKING_TARGET
#else
#define Z62_AF_SHORTCUT_TARGETS Z62_AF_SHORTCUT_WIDE_TARGETS
#endif
#define Z62_SOUND_CLIP_COUNT 5u
#define Z62_WIDE_AF_MIN 5u
#define Z62_WIDE_AF_MAX 20u
#define Z62_CONFIG_DEFAULTS {\
    Z62_CFG_DEFAULT_PROFILE_GRID_STYLE,Z62_CFG_DEFAULT_PROFILE_AUTO_ROTATE,\
    Z62_CFG_DEFAULT_PROFILE_PHOTO_ZEBRA_PATTERN,Z62_CFG_DEFAULT_PROFILE_PHOTO_ZEBRA_THRESHOLD,\
    Z62_CFG_DEFAULT_PROFILE_DISP_ENABLED,\
    {Z62_CFG_DEFAULT_PROFILE_DISP_COMPONENT0,Z62_CFG_DEFAULT_PROFILE_DISP_COMPONENT1,\
     Z62_CFG_DEFAULT_PROFILE_DISP_COMPONENT2,Z62_CFG_DEFAULT_PROFILE_DISP_COMPONENT3},\
    {Z62_CFG_DEFAULT_PROFILE_AF_SHORTCUT0,Z62_CFG_DEFAULT_PROFILE_AF_SHORTCUT1,\
     Z62_CFG_DEFAULT_PROFILE_AF_SHORTCUT2,Z62_CFG_DEFAULT_PROFILE_AF_SHORTCUT3,\
     Z62_CFG_DEFAULT_PROFILE_AF_SHORTCUT4},\
    Z62_CFG_DEFAULT_PROFILE_WIFI_REGION,Z62_CFG_DEFAULT_PROFILE_WIFI_80MHZ,\
    Z62_CFG_DEFAULT_PROFILE_SOUND_CHOICE,Z62_CFG_DEFAULT_PROFILE_SOUND_EVERY_FRAME,\
    Z62_CFG_DEFAULT_PROFILE_SOUND_VOLUME,Z62_CFG_DEFAULT_PROFILE_PLAYBACK_FILTER,\
    {Z62_CFG_DEFAULT_PROFILE_WIDE_AF0,Z62_CFG_DEFAULT_PROFILE_WIDE_AF1},\
    Z62_CFG_DEFAULT_PROFILE_WIDE_AF_SELECTED,Z62_CFG_DEFAULT_PROFILE_PIXEL_SHIFT}

enum { Z62_DISP_SHUTTER=1u, Z62_DISP_APERTURE=2u, Z62_DISP_ISO=4u,
       Z62_DISP_SHOOTING=8u, Z62_DISP_RELEASE=16u,
       Z62_DISP_FOCUS=32u, Z62_DISP_STATUS=64u, Z62_DISP_FOCAL=128u };

static inline z62_u32 z62_disp_information(z62_u32 components,z62_u32 preset)
{
    if (!(components&Z62_DISP_INFO)) return 0;
    if (components&Z62_DISP_INFO_DETAIL) return (components>>6)&Z62_DISP_INFO_ALL;
    return preset==1 ? Z62_DISP_SHUTTER|Z62_DISP_APERTURE|Z62_DISP_ISO : Z62_DISP_INFO_ALL;
}

static inline z62_u32 z62_disp_components_valid(z62_u32 components)
{
    if (components&~(31u|Z62_DISP_INFO_DETAIL|Z62_DISP_INFO_FIELDS)) return 0;
    if (!(components&Z62_DISP_INFO_DETAIL)) return components<=31;
    return !!(components&Z62_DISP_INFO)==!!(components&Z62_DISP_INFO_FIELDS);
}

struct z62_config {
    z62_u32 grid_style;
    z62_u32 auto_rotate;
    z62_u32 photo_zebra_pattern;
    z62_u32 photo_zebra_threshold;
    z62_u32 disp_enabled;
    z62_u32 disp_components[Z62_DISP_PAGES];
    z62_u32 af_shortcuts[Z62_AF_SHORTCUT_BUTTONS];
    z62_u32 wifi_region;
    z62_u32 wifi_80mhz;
    z62_u32 sound_choice;
    z62_u32 sound_every_frame;
    z62_u32 sound_volume;
    z62_u32 playback_filter;
    z62_u32 wide_af[2];
    z62_u32 wide_af_selected;
    z62_u32 pixel_shift;
};

#define Z62_CONFIG_USER_KEY_BASE Z62_CFG_KEY_PROFILE_BASE
#define Z62_CONFIG_USER_MARKER 0x5a62c0deu
static struct z62_config z62_config_current=Z62_CONFIG_DEFAULTS;
static z62_u32 z62_config_pending;

static inline z62_u32 z62_wide_af_valid(z62_u32 value)
{
    z62_u32 width=value&255u,height=(value>>8)&255u;
    return width>=Z62_WIDE_AF_MIN && width<=Z62_WIDE_AF_MAX &&
           height>=Z62_WIDE_AF_MIN && height<=Z62_WIDE_AF_MAX && (value>>16)<=2;
}

static inline void z62_config_load_user_record(struct z62_config *config)
{
    config->grid_style=z62_cfg_get_profile_grid_style();
    config->auto_rotate=z62_cfg_get_profile_auto_rotate();
    config->photo_zebra_pattern=z62_cfg_get_profile_photo_zebra_pattern();
    config->photo_zebra_threshold=z62_cfg_get_profile_photo_zebra_threshold();
    config->disp_enabled=z62_cfg_get_profile_disp_enabled();
    config->disp_components[0]=z62_cfg_get_profile_disp_component0();
    config->disp_components[1]=z62_cfg_get_profile_disp_component1();
    config->disp_components[2]=z62_cfg_get_profile_disp_component2();
    config->disp_components[3]=z62_cfg_get_profile_disp_component3();
    config->af_shortcuts[0]=z62_cfg_get_profile_af_shortcut0();
    config->af_shortcuts[1]=z62_cfg_get_profile_af_shortcut1();
    config->af_shortcuts[2]=z62_cfg_get_profile_af_shortcut2();
    config->af_shortcuts[3]=z62_cfg_get_profile_af_shortcut3();
    config->af_shortcuts[4]=z62_cfg_get_profile_af_shortcut4();
    config->wifi_region=z62_cfg_get_profile_wifi_region();
    config->wifi_80mhz=z62_cfg_get_profile_wifi_80mhz();
    config->sound_choice=z62_cfg_get_profile_sound_choice();
    config->sound_every_frame=z62_cfg_get_profile_sound_every_frame();
    config->sound_volume=z62_cfg_get_profile_sound_volume();
    config->playback_filter=z62_cfg_get_profile_playback_filter();
    config->wide_af[0]=z62_cfg_get_profile_wide_af0();
    config->wide_af[1]=z62_cfg_get_profile_wide_af1();
    config->wide_af_selected=z62_cfg_get_profile_wide_af_selected();
    config->pixel_shift=z62_cfg_get_profile_pixel_shift();
}

static inline struct z62_config z62_config_load(void)
{
    struct z62_config config=Z62_CONFIG_DEFAULTS;
    if(z62_cfg_get_profile_marker()==Z62_CONFIG_USER_MARKER)
        z62_config_load_user_record(&config);
    return config;
}

static inline z62_u32 z62_config_save(struct z62_config config)
{
    z62_u32 same=1;
    for(z62_u32 i=0;i<Z62_DISP_PAGES;++i)
        if(config.disp_components[i]!=z62_config_current.disp_components[i]) same=0;
    for(z62_u32 i=0;i<Z62_AF_SHORTCUT_BUTTONS;++i)
        if(config.af_shortcuts[i]!=z62_config_current.af_shortcuts[i]) same=0;
    if(!z62_config_pending && same && config.disp_enabled==z62_config_current.disp_enabled &&
       config.grid_style==z62_config_current.grid_style &&
       config.auto_rotate==z62_config_current.auto_rotate &&
       config.wifi_region==z62_config_current.wifi_region &&
       config.wifi_80mhz==z62_config_current.wifi_80mhz &&
       config.sound_choice==z62_config_current.sound_choice &&
       config.sound_every_frame==z62_config_current.sound_every_frame &&
       config.sound_volume==z62_config_current.sound_volume &&
       config.playback_filter==z62_config_current.playback_filter &&
       config.wide_af[0]==z62_config_current.wide_af[0] &&
       config.wide_af[1]==z62_config_current.wide_af[1] &&
       config.wide_af_selected==z62_config_current.wide_af_selected &&
       config.pixel_shift==z62_config_current.pixel_shift &&
       config.photo_zebra_pattern==z62_config_current.photo_zebra_pattern &&
       config.photo_zebra_threshold==z62_config_current.photo_zebra_threshold) return Z62_USER_CONFIG_OK;
    z62_config_current=config;
    z62_config_pending=1;
    const z62_u32 keys[Z62_CFG_KEY_PROFILE_COUNT]={
        Z62_CFG_KEY_PROFILE_BASE,Z62_CFG_KEY_PROFILE_GRID_STYLE,Z62_CFG_KEY_PROFILE_AUTO_ROTATE,
        Z62_CFG_KEY_PROFILE_PHOTO_ZEBRA_PATTERN,Z62_CFG_KEY_PROFILE_PHOTO_ZEBRA_THRESHOLD,
        Z62_CFG_KEY_PROFILE_DISP_ENABLED,Z62_CFG_KEY_PROFILE_DISP_COMPONENT0,
        Z62_CFG_KEY_PROFILE_DISP_COMPONENT1,Z62_CFG_KEY_PROFILE_DISP_COMPONENT2,
        Z62_CFG_KEY_PROFILE_DISP_COMPONENT3,Z62_CFG_KEY_PROFILE_AF_SHORTCUT0,
        Z62_CFG_KEY_PROFILE_AF_SHORTCUT1,Z62_CFG_KEY_PROFILE_AF_SHORTCUT2,
        Z62_CFG_KEY_PROFILE_AF_SHORTCUT3,Z62_CFG_KEY_PROFILE_AF_SHORTCUT4,
        Z62_CFG_KEY_PROFILE_WIFI_REGION,Z62_CFG_KEY_PROFILE_WIFI_80MHZ,
        Z62_CFG_KEY_PROFILE_SOUND_CHOICE,Z62_CFG_KEY_PROFILE_SOUND_EVERY_FRAME,
        Z62_CFG_KEY_PROFILE_SOUND_VOLUME,Z62_CFG_KEY_PROFILE_PLAYBACK_FILTER,
        Z62_CFG_KEY_PROFILE_WIDE_AF0,Z62_CFG_KEY_PROFILE_WIDE_AF1,
        Z62_CFG_KEY_PROFILE_WIDE_AF_SELECTED,Z62_CFG_KEY_PROFILE_PIXEL_SHIFT
    };
    const z62_u32 values[Z62_CFG_KEY_PROFILE_COUNT]={
        Z62_CONFIG_USER_MARKER,config.grid_style,config.auto_rotate,config.photo_zebra_pattern,
        config.photo_zebra_threshold,config.disp_enabled,
        config.disp_components[0],config.disp_components[1],config.disp_components[2],config.disp_components[3],
        config.af_shortcuts[0],config.af_shortcuts[1],config.af_shortcuts[2],config.af_shortcuts[3],config.af_shortcuts[4],
        config.wifi_region,config.wifi_80mhz,config.sound_choice,config.sound_every_frame,config.sound_volume,
        config.playback_filter,config.wide_af[0],config.wide_af[1],config.wide_af_selected,config.pixel_shift
    };
    z62_u32 result=z62_user_config_set_many(keys,values,Z62_CFG_KEY_PROFILE_COUNT);
    if(result==Z62_USER_CONFIG_OK) z62_config_pending=0;
    return result;
}
#endif
