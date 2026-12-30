#!/usr/bin/env python3
"""Declarative feature and resource registry for z62_extensions.

This module is the single source of truth for:
  * feature metadata and dependency/conflict declarations used by build.py;
  * allocated menu text slots, row ids, config keys, hook points and text items;
  * plugin composition order and unified plugin entry points;
  * the generated C headers sdk/resource_ids.h, sdk/config_schema.h and
    plugins/plugins.generated.h.

Run `python3 z62_extensions/tools/feature_table.py --write` after editing the
tables, or use --check to verify the generated header is in sync.
"""
from __future__ import annotations

import argparse
from dataclasses import dataclass
from pathlib import Path
from typing import Iterable

ROOT = Path(__file__).resolve().parents[1]
HEADER = ROOT / 'sdk' / 'resource_ids.h'
PLUGIN_HEADER = ROOT / 'plugins' / 'plugins.generated.h'
CONFIG_HEADER = ROOT / 'sdk' / 'config_schema.h'


@dataclass(frozen=True)
class Feature:
    key: str
    flags: tuple[str, ...]
    dest: str
    kind: str = 'feature'       # feature | subfeature | diagnostic | benchmark | option | build
    group: str = 'core'
    requires: tuple[str, ...] = ()
    requires_any: tuple[str, ...] = ()
    requires_inactive: tuple[str, ...] = ()
    conflicts: tuple[str, ...] = ()
    implies: tuple[str, ...] = ()
    exclusive_group: str = ''
    default: object | None = None
    minimum: int | None = None
    maximum: int | None = None
    defines: tuple[str, ...] = ()
    experimental: bool = False
    description: str = ''


@dataclass(frozen=True)
class Resource:
    macro: str
    value: int
    owner: str
    note: str = ''


@dataclass(frozen=True)
class TextItem:
    macro: str
    slot: int
    owner: str
    page: str
    texts: tuple[str, ...]


@dataclass(frozen=True)
class ConfigKey:
    macro: str
    name: str
    value: int
    owner: str
    default: int
    kind: str = 'u32'       # bool | enum | u32
    minimum: int | None = None
    maximum: int | None = None
    allowed: tuple[int, ...] = ()
    note: str = ''


@dataclass(frozen=True)
class PluginFile:
    path: str
    condition: str
    owner: str


@dataclass(frozen=True)
class PluginEntry:
    phase: str
    function: str
    condition: str
    owner: str
    error_base: int = 0
    cleanups: tuple[tuple[str, str], ...] = ()


# Single-translation-unit plugin composition.  File order is the include order;
# entry order within each phase is the boot order.  Conditions use the defines
# emitted by build.py (and the defaults in plugins/extensions.c).
PLUGIN_FILES: tuple[PluginFile, ...] = (
    PluginFile('menu_page_diag.h', 'Z62_MENU_PAGE_DIAG', 'menu_page_diag'),
    PluginFile('menu_snapshot_diag.h', 'Z62_MENU_SNAPSHOT_DIAG', 'menu_snapshot_diag'),
    PluginFile('movie_limit.h', 'Z62_WITH_MOVIE', 'movie'),
    PluginFile('movie_rotation.h', 'Z62_WITH_MOVIE_ROTATION', 'video_rotation'),
    PluginFile('raw12_hook_only.h', 'Z62_WITH_RAW12_HOOK_ONLY', 'raw12_hook_only'),
    PluginFile('menu_locale.c', 'Z62_WITH_MENU_LOCALE', 'localization'),
    PluginFile('module_config.h', '', 'module_config'),
    PluginFile('menu_sdk_test.c', 'Z62_MENU_SDK_TEST', 'menu_sdk_test'),
    PluginFile('portrait_menu.c', 'Z62_WITH_PORTRAIT', 'portrait'),
    PluginFile('focal_length.c', 'Z62_FOCAL_LENGTH', 'focal_length'),
    PluginFile('framing_guide.c', 'Z62_WITH_WAVEFORM', 'waveform'),
    PluginFile('ei_indicator.c', 'Z62_WITH_WAVEFORM && Z62_RAW12_VIDEO', 'waveform'),
    PluginFile('waveform_monitor.c', 'Z62_WITH_WAVEFORM', 'waveform'),
    PluginFile('grid_trace.c', 'Z62_WITH_GRID', 'grid'),
)

PLUGIN_PHASES: tuple[str, ...] = ('preconfig', 'ready', 'init', 'install')

PLUGIN_ENTRIES: tuple[PluginEntry, ...] = (
    PluginEntry('preconfig', 'z62_plugin_grid_ready', 'Z62_WITH_GRID', 'grid'),
    PluginEntry('ready', 'z62_plugin_movie_limit_ready', 'Z62_WITH_MOVIE', 'movie'),
    PluginEntry('ready', 'z62_plugin_movie_rotation_ready', 'Z62_WITH_MOVIE_ROTATION', 'video_rotation'),
    PluginEntry('ready', 'z62_plugin_portrait_ready', 'Z62_WITH_PORTRAIT', 'portrait'),
    PluginEntry('init', 'z62_plugin_portrait_install', 'Z62_WITH_PORTRAIT', 'portrait',
                cleanups=(('Z62_WITH_GRID', 'z62_plugin_grid_restore_dispatch'),)),
    PluginEntry('install', 'z62_plugin_menu_locale_install', 'Z62_WITH_MENU_LOCALE', 'localization'),
    PluginEntry('install', 'z62_plugin_grid_install', 'Z62_WITH_GRID', 'grid'),
    PluginEntry('install', 'z62_plugin_waveform_install', 'Z62_WITH_WAVEFORM', 'waveform'),
    PluginEntry('install', 'z62_plugin_raw12_hook_only_install', 'Z62_WITH_RAW12_HOOK_ONLY',
                'raw12_hook_only', error_base=8),
    PluginEntry('install', 'z62_plugin_movie_limit_install', 'Z62_WITH_MOVIE', 'movie'),
    PluginEntry('install', 'z62_plugin_movie_rotation_install', 'Z62_WITH_MOVIE_ROTATION', 'video_rotation'),
    PluginEntry('install', 'z62_plugin_module_config_install', 'Z62_WITH_MODULE_CONFIG', 'module_config'),
    PluginEntry('install', 'z62_plugin_menu_page_diag_install', 'Z62_MENU_PAGE_DIAG',
                'menu_page_diag', error_base=0x100),
    PluginEntry('install', 'z62_plugin_menu_snapshot_diag_install', 'Z62_MENU_SNAPSHOT_DIAG',
                'menu_snapshot_diag', error_base=0x110),
    PluginEntry('install', 'z62_plugin_menu_sdk_test_install', 'Z62_MENU_SDK_TEST',
                'menu_sdk_test', error_base=0x120),
)


# Functional groups used for semantic test matrix generation.  Keep feature
# groups descriptive of the subsystem/function rather than the build kind.
GROUPS: dict[str, str] = {
    'core': 'build and platform flags',
    'portrait': 'portrait UI and hook diagnostics',
    'focus': 'focus diagnostics',
    'waveform': 'waveform and framing guide',
    'grid': 'framing grid and its diagnostics',
    'battery': 'battery percentage display',
    'recording': 'movie duration and orientation metadata',
    'raw12': 'ZRV RAW video pipeline and its diagnostics',
    'opengate': 'OpenGate recording geometry',
    'menu': 'menu diagnostics and standalone menu tests',
    'benchmark': 'write and capture benchmarks',
    'localization': 'native menu text catalog and dynamic text reservation',
}

# Keep this table in sync with argparse in build.py.  `flags` lists every
# synonym sharing the destination; constraints are evaluated after positive
# implications (for example --battery-percent implies --portrait).
FEATURES: tuple[Feature, ...] = (
    Feature('portrait', ('--portrait',), 'portrait', group='portrait', defines=('Z62_WITH_PORTRAIT',), description='Rotate LCD shooting/menu UI'),
    Feature('portrait_no_hooks', ('--portrait-no-hooks',), 'portrait_no_hooks', kind='diagnostic', group='portrait', requires=('portrait',), exclusive_group='portrait_hook'),
    Feature('portrait_draw_hook', ('--portrait-draw-hook',), 'portrait_draw_hook', kind='diagnostic', group='portrait', requires=('portrait',), exclusive_group='portrait_hook'),
    Feature('portrait_nav_hook', ('--portrait-nav-hook',), 'portrait_nav_hook', kind='diagnostic', group='portrait', requires=('portrait',), exclusive_group='portrait_hook'),
    Feature('portrait_touch_hook', ('--portrait-touch-hook',), 'portrait_touch_hook', kind='diagnostic', group='portrait', requires=('portrait',), exclusive_group='portrait_hook'),
    Feature('portrait_live_hook', ('--portrait-live-hook',), 'portrait_live_hook', kind='diagnostic', group='portrait', requires=('portrait',), exclusive_group='portrait_hook'),
    Feature('portrait_live_probe_hook', ('--portrait-live-probe-hook',), 'portrait_live_probe_hook', kind='diagnostic', group='portrait', requires=('portrait',), exclusive_group='portrait_hook'),
    Feature('portrait_live_invalidate_probe_hook', ('--portrait-live-invalidate-probe-hook',), 'portrait_live_invalidate_probe_hook', kind='diagnostic', group='portrait', requires=('portrait',), exclusive_group='portrait_hook'),
    Feature('portrait_touch_slot_hook', ('--portrait-touch-slot-hook',), 'portrait_touch_slot_hook', kind='diagnostic', group='portrait', requires=('portrait',), exclusive_group='portrait_hook'),
    Feature('portrait_page_hook', ('--portrait-page-hook',), 'portrait_page_hook', kind='diagnostic', group='portrait', requires=('portrait',), exclusive_group='portrait_hook'),
    Feature('portrait_menu_refresh_hook', ('--portrait-menu-refresh-hook',), 'portrait_menu_refresh_hook', kind='diagnostic', group='portrait', requires=('portrait',), exclusive_group='portrait_hook'),
    Feature('evf', ('--evf',), 'evf', group='portrait', implies=('portrait',), defines=('Z62_EVF_PORTRAIT',), description='Experimental EVF portrait path'),
    Feature('movie', ('--movie',), 'movie', group='recording', defines=('Z62_WITH_MOVIE',), description='Movie duration extension'),
    Feature('video_rotation', ('--video-rotation',), 'video_rotation', group='recording', defines=('Z62_WITH_MOVIE_ROTATION',), description='Write MOV/MP4 orientation metadata'),
    Feature('waveform', ('--waveform',), 'waveform', group='waveform', defines=('Z62_WITH_WAVEFORM',), description='Histogram/waveform and framing guide'),
    Feature('grid', ('--grid',), 'grid', group='grid', defines=('Z62_WITH_GRID',), description='Framing grid rewrite and overlay'),
    Feature('grid_2x2', ('--grid-2x2',), 'grid_2x2', kind='subfeature', group='grid', requires=('grid',), defines=('Z62_GRID_2X2',)),
    Feature('grid_qemu_test', ('--grid-qemu-test',), 'grid_qemu_test', kind='diagnostic', group='grid', requires=('grid',), defines=('Z62_GRID_QEMU_TEST',)),
    Feature('grid_probe', ('--grid-probe',), 'grid_probe', kind='diagnostic', group='grid', requires=('grid',)),
    Feature('grid_direct_test', ('--grid-direct-test',), 'grid_direct_test', kind='diagnostic', group='grid', requires=('grid', 'grid_probe'), conflicts=('grid_direct_off',)),
    Feature('grid_direct_off', ('--grid-direct-off',), 'grid_direct_off', kind='diagnostic', group='grid', requires=('grid', 'grid_probe'), conflicts=('grid_direct_test',)),
    Feature('grid_direct_style', ('--grid-direct-style',), 'grid_direct_style', kind='option', group='grid', requires=('grid_direct_test',), minimum=0, maximum=4),
    Feature('battery_percent', ('--battery-percent',), 'battery_percent', group='battery', requires_inactive=('no_module_config', 'raw_menu_test', 'menu_page_diag', 'focus_probe'), implies=('portrait', 'portrait_live_invalidate_probe_hook'), defines=('Z62_BATTERY_PERCENT',)),
    Feature('focal_length', ('--focal-length',), 'focal_length', group='focus', experimental=True, requires_inactive=('no_module_config', 'raw_menu_test', 'menu_page_diag', 'focus_probe'), implies=('portrait', 'portrait_live_invalidate_probe_hook'), defines=('Z62_FOCAL_LENGTH',)),
    Feature('raw12_video', ('--raw12-video',), 'raw12_video', group='raw12', conflicts=('nef_dump', 'write_bench', 'write_latency_bench', 'write_zrv_bench', 'menu_page_diag', 'menu_snapshot_diag'), defines=('Z62_RAW12_VIDEO', 'Z62_RAW12_VIDEO_ZRV13', 'Z62_RAW12_VIDEO_AUDIO', 'Z62_RAW12_VIDEO_PREVIEW_RING', 'Z62_RAW12_VIDEO_LARGE_SLOTS', 'Z62_RAW12_VIDEO_HASH_ACCEPT')),
    Feature('raw12_video_write_chunk', ('--raw12-video-write-chunk',), 'raw12_video_write_chunk', kind='option', group='raw12', requires=('raw12_video',), default=2097152),
    Feature('raw12_video_cfb_warmup_probe', ('--raw12-video-cfb-warmup-probe',),
            'raw12_video_cfb_warmup_probe', kind='diagnostic', group='raw12', experimental=True,
            requires=('raw12_video_startup_probe', 'raw12_video_uhd_10mb'),
            conflicts=('raw12_video_uhd_two_slot_probe', 'raw12_video_pool_probe',
                       'raw12_video_write_bench', 'raw12_video_standby_test'),
            defines=('Z62_RAW12_VIDEO_CFB_WARMUP_PROBE',)),
    Feature('raw12_video_startup_probe', ('--raw12-video-startup-probe',), 'raw12_video_startup_probe',
            kind='diagnostic', group='raw12', experimental=True,
            requires=('raw12_video_mxic_test', 'raw12_video_mxic_window', 'raw12_video_source_trace', 'raw12_video_direct_write'),
            defines=('Z62_RAW12_VIDEO_STARTUP_PROBE',)),
    Feature('raw12_video_mxic_test', ('--raw12-video-mxic-test',), 'raw12_video_mxic_test', kind='diagnostic', group='raw12', requires=('raw12_video',), defines=('Z62_RAW12_VIDEO_MXIC_TEST',)),
    Feature('raw12_video_hplus_table', ('--raw12-video-hplus-table',), 'raw12_video_hplus_table', kind='diagnostic', group='raw12', requires=('raw12_video', 'raw12_video_mxic_test'), defines=('Z62_RAW12_VIDEO_HPLUS_TABLE',)),
    Feature('raw12_video_source_trace', ('--raw12-video-source-trace',), 'raw12_video_source_trace', kind='diagnostic', group='raw12', requires=('raw12_video',), defines=('Z62_RAW12_VIDEO_SOURCE_TRACE_EXPORT',)),
    Feature('raw12_video_write_bench', ('--raw12-video-write-bench',), 'raw12_video_write_bench', kind='benchmark', group='benchmark', requires=('raw12_video', 'raw12_video_source_trace'), defines=('Z62_RAW12_VIDEO_WRITE_BENCH',)),
    Feature('raw12_video_queue_trace', ('--raw12-video-queue-trace',), 'raw12_video_queue_trace', kind='diagnostic', group='raw12', requires=('raw12_video', 'raw12_video_source_trace'), defines=('Z62_RAW12_VIDEO_QUEUE_TRACE',)),
    Feature('raw12_video_direct_write', ('--raw12-video-direct-write',), 'raw12_video_direct_write', kind='subfeature', group='raw12', requires=('raw12_video',), defines=('Z62_RAW12_VIDEO_DIRECT_WRITE',)),
    Feature('raw12_video_coalesce_gaps', ('--raw12-video-coalesce-gaps',), 'raw12_video_coalesce_gaps', kind='subfeature', group='raw12', requires=('raw12_video',), defines=('Z62_RAW12_VIDEO_COALESCE_GAPS',)),
    Feature('raw12_video_10bit', ('--raw12-video-10bit',), 'raw12_video_10bit', kind='diagnostic', group='raw12', requires=('raw12_video',), defines=('Z62_RAW12_VIDEO_10BIT',), experimental=True),
    Feature('raw12_video_mxic_window', ('--raw12-video-mxic-window',), 'raw12_video_mxic_window', kind='subfeature', group='raw12', requires=('raw12_video',), defines=('Z62_RAW12_VIDEO_MXIC_WINDOW',)),
    Feature('raw12_video_class_pool', ('--raw12-video-class-pool', '--raw12-video-generic-pool'), 'raw12_video_class_pool', kind='option', group='raw12'),
    Feature('raw12_video_large_slots', ('--raw12-video-large-slots', '--raw12-video-no-large-slots'), 'raw12_video_large_slots', kind='option', group='raw12'),
    Feature('raw12_video_hash_accept', ('--raw12-video-hash-accept', '--raw12-video-hash-strict'), 'raw12_video_hash_accept', kind='option', group='raw12'),
    Feature('raw12_video_no_preview_ring', ('--raw12-video-no-preview-ring',), 'raw12_video_no_preview_ring', kind='diagnostic', group='raw12', requires=('raw12_video',)),
    Feature('raw12_video_standby_test', ('--raw12-video-standby-test',), 'raw12_video_standby_test', kind='diagnostic', group='raw12', requires=('raw12_video',), defines=('Z62_RAW12_VIDEO_STANDBY_TEST',)),
    Feature('raw12_standby_probe', ('--raw12-standby-probe',), 'raw12_standby_probe', kind='diagnostic', group='raw12', conflicts=('raw12_video', 'nef_dump', 'write_bench', 'write_latency_bench', 'write_zrv_bench', 'write_zrv_bench_video', 'write_zrv_bench_direct', 'write_zrv_bench_dual'), defines=('Z62_RAW12_STANDBY_PROBE',)),
    Feature('raw12_hook_priority', ('--raw12-hook-priority',), 'raw12_hook_priority', kind='option', group='raw12', requires_any=('raw12_video', 'write_zrv_bench'), default=0),
    Feature('raw12_hook_core', ('--raw12-hook-core',), 'raw12_hook_core', kind='option', group='raw12', requires_any=('raw12_video', 'write_zrv_bench'), default=1),
    Feature('raw12_card_priority', ('--raw12-card-priority',), 'raw12_card_priority', kind='option', group='raw12', requires_any=('raw12_video', 'write_zrv_bench'), default=0),
    Feature('raw12_card_core', ('--raw12-card-core',), 'raw12_card_core', kind='option', group='raw12', requires_any=('raw12_video', 'write_zrv_bench'), default=1),
    Feature('raw12_video_wide_dma', ('--raw12-video-wide-dma',), 'raw12_video_wide_dma', kind='subfeature', group='raw12', requires=('raw12_video',), defines=('Z62_RAW12_VIDEO_WIDE_DMA',)),
    Feature('raw12_video_advance2', ('--raw12-video-advance2',), 'raw12_video_advance2', kind='subfeature', group='raw12', requires=('raw12_video',), defines=('Z62_RAW12_VIDEO_ADVANCE2',)),
    Feature('raw12_video_tear_probe', ('--raw12-video-tear-probe',), 'raw12_video_tear_probe', kind='diagnostic', group='raw12', requires=('raw12_video_direct_source', 'raw12_video_source_trace'), conflicts=('raw12_video_write_bench',), defines=('Z62_RAW12_VIDEO_TEAR_PROBE',), experimental=True),
    Feature('raw12_video_uhd_9mb_probe', ('--raw12-video-uhd-9mb-probe',),
            'raw12_video_uhd_9mb_probe', kind='diagnostic', group='raw12', experimental=True,
            requires=('raw12_video_uhd_10mb', 'raw12_video_startup_probe'),
            conflicts=('raw12_video_cfb_warmup_probe', 'raw12_video_uhd_two_slot_probe',
                       'raw12_video_pool_probe', 'raw12_video_write_bench', 'raw12_video_standby_test'),
            defines=('Z62_RAW12_VIDEO_UHD_9MB_PROBE',)),
    Feature('raw12_video_uhd_class45_probe', ('--raw12-video-uhd-class45-probe',),
            'raw12_video_uhd_class45_probe', kind='diagnostic', group='raw12', experimental=True,
            implies=('raw12_video_uhd_two_slot_probe',),
            defines=('Z62_RAW12_VIDEO_UHD_CLASS45_PROBE',)),
    Feature('raw12_video_uhd_two_slot_probe', ('--raw12-video-uhd-two-slot-probe',),
            'raw12_video_uhd_two_slot_probe', kind='diagnostic', group='raw12', experimental=True,
            requires=('raw12_video_uhd_10mb', 'raw12_video_source_trace'),
            conflicts=('raw12_video_pool_probe', 'raw12_video_write_bench'),
            defines=('Z62_RAW12_VIDEO_UHD_TWO_SLOT_PROBE',)),
    Feature('raw12_video_uhd_10mb', ('--raw12-video-uhd-10mb',), 'raw12_video_uhd_10mb', kind='subfeature', group='raw12', requires=('raw12_video_direct_source', 'raw12_video_class_pool', 'raw12_video_large_slots'), defines=('Z62_RAW12_VIDEO_UHD_10MB',)),
    Feature('raw12_video_direct_source', ('--raw12-video-direct-source',), 'raw12_video_direct_source', kind='subfeature', group='raw12', requires=('raw12_video',), conflicts=('raw12_video_10bit', 'raw12_video_no_preview_ring'), defines=('Z62_RAW12_VIDEO_DIRECT_SOURCE',)),
    Feature('raw12_video_pool_probe', ('--raw12-video-pool-probe',), 'raw12_video_pool_probe', kind='diagnostic', group='raw12', requires=('raw12_video',), defines=('Z62_RAW12_VIDEO_POOL_PROBE',)),
    Feature('opengate', ('--opengate',), 'opengate', group='opengate', requires=('raw12_video',), defines=('Z62_WITH_OPENGATE',), experimental=True, description='OpenGate capture geometry (nightly)'),
    Feature('opengate_mov', ('--opengate-mov',), 'opengate_mov', kind='subfeature', group='opengate', requires=('opengate',), defines=('Z62_OPENGATE_MOV',), experimental=True),
    Feature('nef_dump', ('--nef-dump',), 'nef_dump', kind='diagnostic', group='raw12', conflicts=('raw12_video', 'write_bench', 'write_latency_bench', 'write_zrv_bench', 'menu_page_diag', 'menu_snapshot_diag'), defines=('Z62_NEF_DUMP',)),
    Feature('write_bench', ('--write-bench',), 'write_bench', kind='benchmark', group='benchmark', conflicts=('raw12_video', 'nef_dump', 'write_latency_bench', 'write_zrv_bench', 'menu_page_diag', 'menu_snapshot_diag'), defines=('Z62_RAW12_WRITE_BENCH',)),
    Feature('write_bench_4k24', ('--write-bench-4k24',), 'write_bench_4k24', kind='benchmark', group='benchmark', implies=('write_bench',), defines=('Z62_RAW12_WRITE_BENCH_4K24',)),
    Feature('write_latency_bench', ('--write-latency-bench',), 'write_latency_bench', kind='benchmark', group='benchmark', conflicts=('write_bench', 'write_bench_4k24', 'write_zrv_bench', 'raw12_video', 'nef_dump', 'menu_page_diag', 'menu_snapshot_diag'), defines=('Z62_RAW12_WRITE_LATENCY_BENCH',)),
    Feature('write_zrv_bench', ('--write-zrv-bench',), 'write_zrv_bench', kind='benchmark', group='benchmark', conflicts=('raw12_video', 'nef_dump', 'write_bench', 'write_latency_bench', 'menu_page_diag', 'menu_snapshot_diag'), defines=('Z62_RAW12_WRITE_ZRV_BENCH',)),
    Feature('write_zrv_bench_video', ('--write-zrv-bench-video',), 'write_zrv_bench_video', kind='benchmark', group='benchmark', implies=('write_zrv_bench',), defines=('Z62_RAW12_WRITE_ZRV_BENCH_VIDEO',)),
    Feature('write_zrv_bench_direct', ('--write-zrv-bench-direct',), 'write_zrv_bench_direct', kind='benchmark', group='benchmark', implies=('write_zrv_bench',), defines=('Z62_RAW12_WRITE_ZRV_BENCH_DIRECT',)),
    Feature('write_zrv_bench_dual', ('--write-zrv-bench-dual',), 'write_zrv_bench_dual', kind='benchmark', group='benchmark', implies=('write_zrv_bench_video', 'write_zrv_bench'), defines=('Z62_RAW12_WRITE_ZRV_BENCH_DUAL',)),
    Feature('write_bench_volume', ('--write-bench-volume',), 'write_bench_volume', kind='option', group='benchmark', requires_any=('write_bench', 'write_latency_bench', 'write_zrv_bench'), default='auto'),
    Feature('focus_probe', ('--focus-probe',), 'focus_probe', kind='diagnostic', group='focus', conflicts=('battery_percent',), implies=('portrait',)),
    Feature('menu_page_diag', ('--menu-page-diag',), 'menu_page_diag', kind='diagnostic', group='menu', conflicts=('portrait', 'evf', 'movie', 'video_rotation', 'focus_probe', 'grid', 'battery_percent', 'raw12_video', 'menu_snapshot_diag')),
    Feature('menu_snapshot_diag', ('--menu-snapshot-diag',), 'menu_snapshot_diag', kind='diagnostic', group='menu', requires=('no_module_config',), conflicts=('portrait', 'evf', 'movie', 'video_rotation', 'focus_probe', 'grid', 'battery_percent', 'raw12_video', 'menu_page_diag')),
    Feature('menu_sdk_test', ('--menu-sdk-test',), 'menu_sdk_test', kind='diagnostic', group='menu', requires=('no_module_config',), conflicts=('portrait', 'evf', 'movie', 'video_rotation', 'focus_probe', 'grid', 'battery_percent', 'raw12_video', 'nef_dump', 'write_bench', 'write_latency_bench', 'write_zrv_bench', 'menu_page_diag', 'menu_snapshot_diag')),
    Feature('raw_menu_test', ('--raw-menu-test',), 'raw_menu_test', kind='diagnostic', group='menu', conflicts=('raw12_video', 'nef_dump', 'write_bench', 'write_latency_bench', 'write_zrv_bench', 'menu_page_diag', 'menu_snapshot_diag', 'menu_sdk_test', 'battery_percent')),
    Feature('menu_locale', ('--menu-locale',), 'menu_locale', group='localization',
            requires_any=('grid', 'battery_percent', 'focal_length', 'raw12_video', 'raw_menu_test', 'waveform'),
            defines=('Z62_WITH_MENU_LOCALE',), experimental=True,
            description='Localized setup-menu labels (EN/SC/TC) with reserved dynamic text rows'),
    Feature('no_module_config', ('--no-module-config',), 'no_module_config', kind='build', group='core'),
    Feature('no_loaded_indicator', ('--no-loaded-indicator',), 'no_loaded_indicator', kind='build', group='core'),
    Feature('portrait_popup_diag', ('--portrait-popup-diag',), 'portrait_popup_diag', kind='diagnostic', group='portrait', requires=('raw12_video', 'portrait_live_invalidate_probe_hook')),
    Feature('portrait_video_ui_diag', ('--portrait-video-ui-diag',), 'portrait_video_ui_diag', kind='diagnostic', group='portrait', implies=('portrait_popup_diag',)),
)
FEATURE_BY_KEY = {feature.key: feature for feature in FEATURES}
FEATURE_BY_FLAG = {flag: feature for feature in FEATURES for flag in feature.flags}

# Named build profiles. `nightly` may include experimental features once they
# exist; `release` must remain the stable/release-validated feature set.
PROFILES: dict[str, tuple[str, ...]] = {
    'nightly': (
        'portrait', 'movie', 'video_rotation', 'battery_percent', 'focal_length', 'waveform', 'grid',
        'raw12_video', 'raw12_video_source_trace', 'raw12_video_queue_trace',
        'raw12_video_direct_write', 'raw12_video_advance2', 'raw12_video_direct_source',
        'raw12_video_uhd_10mb',
        'opengate', 'opengate_mov', 'raw12_video_mxic_window', 'raw12_video_mxic_test',
        'raw12_video_startup_probe',
    ),
    'release': (
        'portrait', 'movie', 'video_rotation', 'battery_percent', 'waveform', 'grid',
        'raw12_video', 'raw12_video_source_trace', 'raw12_video_queue_trace',
        'raw12_video_direct_write', 'raw12_video_advance2', 'raw12_video_direct_source',
        'raw12_video_uhd_10mb',
        'raw12_video_mxic_window', 'raw12_video_mxic_test',
    ),
}
PROFILE_OPTIONS: dict[str, dict[str, int | str | bool]] = {
    'nightly': {
        'raw12_hook_priority': 8, 'raw12_hook_core': 1,
        'raw12_card_priority': 10, 'raw12_card_core': 2,
    },
    'release': {
        'raw12_hook_priority': 8, 'raw12_hook_core': 1,
        'raw12_card_priority': 10, 'raw12_card_core': 2,
    },
}


# ---------------------------------------------------------------------------
# Resource allocation tables
# ---------------------------------------------------------------------------

# Dynamic text slot namespace: 0..299 (C1.70).  Grid reserves 250..254,
# setup root rows reserve 255..259 plus 260 with focal length, feature labels are 260..299.
TEXT_ITEMS: tuple[TextItem, ...] = (
    TextItem('Z62_TEXT_SLOT_GRID_OFF', 250, 'grid', 'grid_menu', ('Off',)),
    TextItem('Z62_TEXT_SLOT_GRID_4X4', 251, 'grid', 'grid_menu', ('4x4',)),
    TextItem('Z62_TEXT_SLOT_GRID_3X3', 252, 'grid', 'grid_menu', ('3x3',)),
    TextItem('Z62_TEXT_SLOT_GRID_GOLDEN', 253, 'grid', 'grid_menu', ('Golden ratio',)),
    TextItem('Z62_TEXT_SLOT_GRID_2X2', 254, 'grid', 'grid_menu', ('2x2',)),
    TextItem('Z62_TEXT_SLOT_RAW_12BIT', 261, 'raw12', 'raw_page', ('12-bit',)),
    TextItem('Z62_TEXT_SLOT_RAW_VOLUME', 262, 'raw12', 'raw_page', ('ZRV card: Auto','ZRV card: A (CFB)','ZRV card: B (SD)')),
    TextItem('Z62_TEXT_SLOT_RAW_SUPPRESS_MOV', 263, 'raw12', 'raw_page', ('Suppress MOV: Off','Suppress MOV: On')),
    TextItem('Z62_TEXT_SLOT_RAW_VOLUME_AUTO', 264, 'raw12', 'raw_volume_page', ('Auto',)),
    TextItem('Z62_TEXT_SLOT_RAW_VOLUME_A', 265, 'raw12', 'raw_volume_page', ('A (CFB)',)),
    TextItem('Z62_TEXT_SLOT_RAW_VOLUME_B', 266, 'raw12', 'raw_volume_page', ('B (SD)',)),
    TextItem('Z62_TEXT_SLOT_RAW_SUPPRESS_ON', 267, 'raw12', 'raw_mov_page', ('On',)),
    TextItem('Z62_TEXT_SLOT_EI_OFF', 268, 'ei', 'ei_page', ('Off',)),
    TextItem('Z62_TEXT_SLOT_EI_100', 269, 'ei', 'ei_page', ('EI 100',)),
    TextItem('Z62_TEXT_SLOT_EI_125', 270, 'ei', 'ei_page', ('EI 125',)),
    TextItem('Z62_TEXT_SLOT_EI_160', 271, 'ei', 'ei_page', ('EI 160',)),
    TextItem('Z62_TEXT_SLOT_EI_200', 272, 'ei', 'ei_page', ('EI 200',)),
    TextItem('Z62_TEXT_SLOT_EI_250', 273, 'ei', 'ei_page', ('EI 250',)),
    TextItem('Z62_TEXT_SLOT_EI_320', 274, 'ei', 'ei_page', ('EI 320',)),
    TextItem('Z62_TEXT_SLOT_EI_400', 275, 'ei', 'ei_page', ('EI 400',)),
    TextItem('Z62_TEXT_SLOT_HIST_HIST', 276, 'waveform', 'hist_photo/video_page', ('HIST',)),
    TextItem('Z62_TEXT_SLOT_HIST_WAVE', 277, 'waveform', 'hist_photo/video_page', ('WAVE',)),
    TextItem('Z62_TEXT_SLOT_HIST_RAW', 278, 'waveform', 'hist_video_page', ('RAW LIN(REC)',)),
    TextItem('Z62_TEXT_SLOT_HIST_RGB', 279, 'waveform', 'hist_photo/video_page', ('RGB',)),
    TextItem('Z62_TEXT_SLOT_HIST_PHOTO_LABEL', 280, 'waveform', 'photo_menu_root', ('Histogram display',)),
    TextItem('Z62_TEXT_SLOT_HIST_PHOTO_VALUE', 281, 'waveform', 'photo_menu_root', ('HIST','WAVE','RGB')),
    TextItem('Z62_TEXT_SLOT_HIST_VIDEO_LABEL', 282, 'waveform', 'movie_menu_root', ('Histogram display',)),
    TextItem('Z62_TEXT_SLOT_HIST_VIDEO_VALUE', 283, 'waveform', 'movie_menu_root', ('HIST','WAVE','RGB','RAW LIN(REC)','RAW LOG(REC)')),
    TextItem('Z62_TEXT_SLOT_GUIDE_OFF', 284, 'waveform', 'framing_guide_page', ('Off',)),
    TextItem('Z62_TEXT_SLOT_GUIDE_11', 285, 'waveform', 'framing_guide_page', ('1:1',)),
    TextItem('Z62_TEXT_SLOT_GUIDE_43', 286, 'waveform', 'framing_guide_page', ('4:3',)),
    TextItem('Z62_TEXT_SLOT_GUIDE_21', 287, 'waveform', 'framing_guide_page', ('2:1',)),
    TextItem('Z62_TEXT_SLOT_GUIDE_235', 288, 'waveform', 'framing_guide_page', ('2.35:1',)),
    TextItem('Z62_TEXT_SLOT_GUIDE_31', 289, 'waveform', 'framing_guide_page', ('3:1',)),
    TextItem('Z62_TEXT_SLOT_OPENGATE_24', 290, 'opengate', 'movie_size_page', ('OpenGate 24p',)),
    TextItem('Z62_TEXT_SLOT_OPENGATE_25', 291, 'opengate', 'movie_size_page', ('OpenGate 25p',)),
    TextItem('Z62_TEXT_SLOT_OPENGATE_30', 292, 'opengate', 'movie_size_page', ('OpenGate 30p',)),
    TextItem('Z62_TEXT_SLOT_OPENGATE_50', 293, 'opengate', 'movie_size_page', ('OpenGate 50p',)),
    TextItem('Z62_TEXT_SLOT_OPENGATE_60', 294, 'opengate', 'movie_size_page', ('OpenGate 60p',)),
    TextItem('Z62_TEXT_SLOT_INFO_VALUE', 295, 'info_page', 'setup_root', ('INFO',)),
    TextItem('Z62_TEXT_SLOT_BATTERY_PERCENT', 296, 'battery_percent', 'live_overlay', ('0-100%',)),
    TextItem('Z62_TEXT_SLOT_SHARED_OFF', 297, 'module_config', 'shared_toggle', ('Off',)),
    TextItem('Z62_TEXT_SLOT_SHARED_ON', 298, 'module_config', 'shared_toggle', ('On',)),
    TextItem('Z62_TEXT_SLOT_ROTATION_TITLE', 299, 'portrait', 'rotation_page', ('Auto rotate',)),
)

NATIVE_TEXT_IDS: tuple[Resource, ...] = (
    Resource('Z62_NATIVE_TEXT_GRID_GOLDEN', 0x9e4, 'grid', 'legacy menu_locale first custom ID'),
    Resource('Z62_NATIVE_TEXT_INFO_BASE', 0x9e5, 'info_page', 'first custom INFO label ID; 7 labels 0x9e5..0x9eb'),
    Resource('Z62_NATIVE_TEXT_HIST_RAW_LOG', 0x9ec, 'waveform', 'first custom native text ID after INFO labels'),
    Resource('Z62_NATIVE_TEXT_BATTERY_OBJECT', 0x2f20, 'battery_percent', 'battery live text object id'),
)

ROW_IDS: tuple[Resource, ...] = (
    Resource('Z62_ROW_ID_SETUP_ROW_BASE', 0x2ff0, 'setup_menu', 'setup root rows: base + row (0..7 safe, grid starts 0x2ff8)'),
    Resource('Z62_ROW_ID_GRID_BASE', 0x2ff8, 'grid', 'grid rows: base + row (0..4)'),
    Resource('Z62_ROW_ID_RAW_OFF', 0x2f60, 'raw12', 'RAW menu Off'),
    Resource('Z62_ROW_ID_RAW_12BIT', 0x2f61, 'raw12', 'RAW menu 12-bit'),
    Resource('Z62_ROW_ID_GUIDE_OFF', 0x2f65, 'waveform', 'Framing guide Off'),
    Resource('Z62_ROW_ID_GUIDE_11', 0x2f66, 'waveform', 'Framing guide 1:1'),
    Resource('Z62_ROW_ID_GUIDE_43', 0x2f67, 'waveform', 'Framing guide 4:3'),
    Resource('Z62_ROW_ID_GUIDE_21', 0x2f68, 'waveform', 'Framing guide 2:1'),
    Resource('Z62_ROW_ID_GUIDE_235', 0x2f69, 'waveform', 'Framing guide 2.35:1'),
    Resource('Z62_ROW_ID_GUIDE_31', 0x2f6a, 'waveform', 'Framing guide 3:1'),
    Resource('Z62_ROW_ID_EI_OFF', 0x2f6b, 'ei', 'EI menu Off'),
    Resource('Z62_ROW_ID_EI_100', 0x2f6c, 'ei', 'EI menu EI 100'),
    Resource('Z62_ROW_ID_EI_125', 0x2f6d, 'ei', 'EI menu EI 125'),
    Resource('Z62_ROW_ID_EI_160', 0x2f6e, 'ei', 'EI menu EI 160'),
    Resource('Z62_ROW_ID_EI_200', 0x2f6f, 'ei', 'EI menu EI 200'),
    Resource('Z62_ROW_ID_EI_250', 0x2f70, 'ei', 'EI menu EI 250'),
    Resource('Z62_ROW_ID_EI_320', 0x2f71, 'ei', 'EI menu EI 320'),
    Resource('Z62_ROW_ID_EI_400', 0x2f72, 'ei', 'EI menu EI 400'),
    Resource('Z62_ROW_ID_RAW_VOLUME_OPEN', 0x2f8a, 'raw12', 'open ZRV card submenu'),
    Resource('Z62_ROW_ID_RAW_SUPPRESS_OPEN', 0x2f8b, 'raw12', 'open Suppress MOV submenu'),
    Resource('Z62_ROW_ID_RAW_VOLUME_AUTO', 0x2f8c, 'raw12', 'ZRV card Auto'),
    Resource('Z62_ROW_ID_RAW_VOLUME_A', 0x2f8d, 'raw12', 'ZRV card A (CFB)'),
    Resource('Z62_ROW_ID_RAW_VOLUME_B', 0x2f8e, 'raw12', 'ZRV card B (SD)'),
    Resource('Z62_ROW_ID_RAW_SUPPRESS_OFF', 0x2f8f, 'raw12', 'Suppress MOV Off'),
    Resource('Z62_ROW_ID_RAW_SUPPRESS_ON', 0x2f90, 'raw12', 'Suppress MOV On'),
    Resource('Z62_ROW_ID_BATTERY_OFF', 0x2f91, 'battery_percent', 'Battery percent Off'),
    Resource('Z62_ROW_ID_FOCAL_OFF', 0x2f96, 'focal_length', 'Focal length Off'),
    Resource('Z62_ROW_ID_BATTERY_ON', 0x2f92, 'battery_percent', 'Battery percent On'),
    Resource('Z62_ROW_ID_FOCAL_ON', 0x2f97, 'focal_length', 'Focal length On'),
    Resource('Z62_ROW_ID_INFO', 0x2f93, 'info_page', 'INFO page row'),
    Resource('Z62_ROW_ID_TEST_ON', 0x2f94, 'menu_sdk_test', 'isolated menu SDK test On'),
    Resource('Z62_ROW_ID_TEST_OFF', 0x2f95, 'menu_sdk_test', 'isolated menu SDK test Off'),
    Resource('Z62_ROW_ID_OPENGATE_24', 0x2fa0, 'opengate', 'OpenGate 24p'),
    Resource('Z62_ROW_ID_OPENGATE_60', 0x2fa1, 'opengate', 'OpenGate 60p'),
    Resource('Z62_ROW_ID_OPENGATE_25', 0x2fa2, 'opengate', 'OpenGate 25p'),
    Resource('Z62_ROW_ID_OPENGATE_30', 0x2fa3, 'opengate', 'OpenGate 30p'),
    Resource('Z62_ROW_ID_OPENGATE_50', 0x2fa4, 'opengate', 'OpenGate 50p'),
    Resource('Z62_ROW_ID_HIST_PHOTO_ROW', 0x2fb0, 'waveform', 'photo menu Histogram display row'),
    Resource('Z62_ROW_ID_HIST_VIDEO_ROW', 0x2fb1, 'waveform', 'movie menu Histogram display row'),
    Resource('Z62_ROW_ID_HIST_OPT_HIST', 0x2fb2, 'waveform', 'photo waveform option HIST'),
    Resource('Z62_ROW_ID_HIST_OPT_WAVE', 0x2fb3, 'waveform', 'photo waveform option WAVE'),
    Resource('Z62_ROW_ID_HIST_VIDEO_HIST', 0x2fb4, 'waveform', 'video waveform option HIST'),
    Resource('Z62_ROW_ID_HIST_VIDEO_WAVE', 0x2fb5, 'waveform', 'video waveform option WAVE'),
    Resource('Z62_ROW_ID_HIST_VIDEO_RAW', 0x2fb6, 'waveform', 'video waveform option RAW LIN'),
    Resource('Z62_ROW_ID_HIST_VIDEO_RAW_LOG', 0x2fb9, 'waveform', 'video waveform option RAW LOG'),
    Resource('Z62_ROW_ID_HIST_PHOTO_RGB', 0x2fb7, 'waveform', 'photo waveform option RGB'),
    Resource('Z62_ROW_ID_HIST_VIDEO_RGB', 0x2fb8, 'waveform', 'video waveform option RGB'),
    Resource('Z62_ROW_ID_ROTATION_ENABLE', 0x2fe0, 'portrait', 'rotation enable row'),
)

CONFIG_KEYS: tuple[ConfigKey, ...] = (
    # Profile config block: key 0 is the record marker, keys 1..24 are the
    # fields of struct z62_config in sdk/config.h.
    ConfigKey('Z62_CFG_KEY_PROFILE_BASE', 'profile_marker', 0x5a620000, 'portrait',
              0, 'u32', note='profile config marker slot (key 0; keys 0..24 reserved)'),
    ConfigKey('Z62_CFG_KEY_PROFILE_GRID_STYLE', 'profile_grid_style', 0x5a620001, 'portrait',
              0xffffffff, 'enum', allowed=(0xffffffff, 0, 1, 2, 3, 4),
              note='profile grid style; 0xffffffff = unset'),
    ConfigKey('Z62_CFG_KEY_PROFILE_AUTO_ROTATE', 'profile_auto_rotate', 0x5a620002, 'portrait',
              1, 'bool', note='profile auto rotate'),
    ConfigKey('Z62_CFG_KEY_PROFILE_PHOTO_ZEBRA_PATTERN', 'profile_photo_zebra_pattern',
              0x5a620003, 'portrait', 0, 'u32', note='profile photo zebra pattern'),
    ConfigKey('Z62_CFG_KEY_PROFILE_PHOTO_ZEBRA_THRESHOLD', 'profile_photo_zebra_threshold',
              0x5a620004, 'portrait', 1, 'u32', note='profile photo zebra threshold'),
    ConfigKey('Z62_CFG_KEY_PROFILE_DISP_ENABLED', 'profile_disp_enabled', 0x5a620005, 'portrait',
              31, 'u32', note='profile DISP page enable bitmask'),
    ConfigKey('Z62_CFG_KEY_PROFILE_DISP_COMPONENT0', 'profile_disp_component0', 0x5a620006, 'portrait',
              3, 'u32', note='profile DISP page 0 components'),
    ConfigKey('Z62_CFG_KEY_PROFILE_DISP_COMPONENT1', 'profile_disp_component1', 0x5a620007, 'portrait',
              1, 'u32', note='profile DISP page 1 components'),
    ConfigKey('Z62_CFG_KEY_PROFILE_DISP_COMPONENT2', 'profile_disp_component2', 0x5a620008, 'portrait',
              10, 'u32', note='profile DISP page 2 components'),
    ConfigKey('Z62_CFG_KEY_PROFILE_DISP_COMPONENT3', 'profile_disp_component3', 0x5a620009, 'portrait',
              21, 'u32', note='profile DISP page 3 components'),
    ConfigKey('Z62_CFG_KEY_PROFILE_AF_SHORTCUT0', 'profile_af_shortcut0', 0x5a62000a, 'portrait',
              0, 'u32', note='profile AF shortcut 0'),
    ConfigKey('Z62_CFG_KEY_PROFILE_AF_SHORTCUT1', 'profile_af_shortcut1', 0x5a62000b, 'portrait',
              0, 'u32', note='profile AF shortcut 1'),
    ConfigKey('Z62_CFG_KEY_PROFILE_AF_SHORTCUT2', 'profile_af_shortcut2', 0x5a62000c, 'portrait',
              0, 'u32', note='profile AF shortcut 2'),
    ConfigKey('Z62_CFG_KEY_PROFILE_AF_SHORTCUT3', 'profile_af_shortcut3', 0x5a62000d, 'portrait',
              0, 'u32', note='profile AF shortcut 3'),
    ConfigKey('Z62_CFG_KEY_PROFILE_AF_SHORTCUT4', 'profile_af_shortcut4', 0x5a62000e, 'portrait',
              0, 'u32', note='profile AF shortcut 4'),
    ConfigKey('Z62_CFG_KEY_PROFILE_WIFI_REGION', 'profile_wifi_region', 0x5a62000f, 'portrait',
              2, 'enum', minimum=0, maximum=2, note='profile Wi-Fi region'),
    ConfigKey('Z62_CFG_KEY_PROFILE_WIFI_80MHZ', 'profile_wifi_80mhz', 0x5a620010, 'portrait',
              0, 'u32', note='profile Wi-Fi 80 MHz setting'),
    ConfigKey('Z62_CFG_KEY_PROFILE_SOUND_CHOICE', 'profile_sound_choice', 0x5a620011, 'portrait',
              0, 'u32', note='profile shutter sound choice'),
    ConfigKey('Z62_CFG_KEY_PROFILE_SOUND_EVERY_FRAME', 'profile_sound_every_frame',
              0x5a620012, 'portrait', 1, 'bool', note='profile sound every frame'),
    ConfigKey('Z62_CFG_KEY_PROFILE_SOUND_VOLUME', 'profile_sound_volume', 0x5a620013, 'portrait',
              5, 'enum', minimum=0, maximum=5, note='profile sound volume'),
    ConfigKey('Z62_CFG_KEY_PROFILE_PLAYBACK_FILTER', 'profile_playback_filter', 0x5a620014, 'portrait',
              0, 'u32', note='profile playback filter'),
    ConfigKey('Z62_CFG_KEY_PROFILE_WIDE_AF0', 'profile_wide_af0', 0x5a620015, 'portrait',
              0x11414, 'u32', note='profile wide AF box 0'),
    ConfigKey('Z62_CFG_KEY_PROFILE_WIDE_AF1', 'profile_wide_af1', 0x5a620016, 'portrait',
              0x21414, 'u32', note='profile wide AF box 1'),
    ConfigKey('Z62_CFG_KEY_PROFILE_WIDE_AF_SELECTED', 'profile_wide_af_selected',
              0x5a620017, 'portrait', 0, 'u32', note='profile wide AF selected box'),
    ConfigKey('Z62_CFG_KEY_PROFILE_PIXEL_SHIFT', 'profile_pixel_shift', 0x5a620018, 'portrait',
              0x20000, 'u32', note='profile pixel shift timing'),
    ConfigKey('Z62_CFG_KEY_HIST_PHOTO', 'hist_photo', 0x5a620019, 'waveform',
              0, 'enum', minimum=0, maximum=2, note='photo histogram/waveform mode'),
    ConfigKey('Z62_CFG_KEY_FRAMING_GUIDE', 'framing_guide', 0x5a62001a, 'waveform',
              0, 'enum', minimum=0, maximum=5, note='framing guide mode'),
    ConfigKey('Z62_CFG_KEY_EI', 'ei_step', 0x5a62001b, 'ei',
              0, 'u32', note='exposure index step; legacy absolute values normalized by exposure_index'),
    ConfigKey('Z62_CFG_KEY_HIST_VIDEO', 'hist_video', 0x5a62001c, 'waveform',
              0, 'enum', minimum=0, maximum=4, note='video histogram/waveform mode; 3=RAW LIN, 4=RAW LOG'),
    ConfigKey('Z62_CFG_KEY_HIST_PANEL', 'hist_panel', 0x5a62001d, 'waveform',
              0, 'enum', minimum=0, maximum=2, note='waveform panel size'),
    ConfigKey('Z62_CFG_KEY_RAW12_ENABLE', 'raw12_enable', 0x5a620100, 'raw12',
              0, 'bool', note='RAW video enable'),
    ConfigKey('Z62_CFG_KEY_RAW12_BIT_DEPTH', 'raw12_bit_depth', 0x5a620101, 'raw12',
              12, 'u32', note='RAW bit depth (legacy/menu compatibility)'),
    ConfigKey('Z62_CFG_KEY_RAW12_VOLUME', 'raw12_volume', 0x5a620102, 'raw12',
              0, 'enum', minimum=0, maximum=2, note='ZRV target volume'),
    ConfigKey('Z62_CFG_KEY_RAW12_SUPPRESS_MOV', 'raw12_suppress_mov', 0x5a620103, 'raw12',
              0, 'bool', note='Suppress MOV recording'),
    ConfigKey('Z62_CFG_KEY_OPENGATE', 'opengate', 0x5a620104, 'opengate',
              0, 'enum', minimum=0, maximum=5, note='OpenGate kind (0..5)'),
    ConfigKey('Z62_CFG_KEY_RAW12_FILE_SEQ', 'raw12_file_seq', 0x5a620105, 'raw12',
              0, 'u32', note='ZRV filename sequence'),
    ConfigKey('Z62_CFG_KEY_BATTERY', 'battery_percent', 0x42505431, 'battery_percent',
              0, 'bool', note='legacy battery percent key (BPT1)'),
    ConfigKey('Z62_CFG_KEY_FOCAL', 'focal_length', 0x464f4331, 'focal_length',
              0, 'bool', note='focal length key (FOC1)'),
)
HOOK_POINTS: tuple[Resource, ...] = (
    Resource('Z62_HOOK_FOCAL_SUBMIT', 0x1052af8a, 'focal_length', 'focal text submission call'),
    Resource('Z62_HOOK_FOCAL_VISIBILITY', 0x1055ff54, 'focal_length', 'widget 60 visibility call'),
    Resource('Z62_HOOK_FOCAL_SUBMIT_BRIDGE', 0x100ffe50, 'focal_length', 'reserved focal text bridge'),
    Resource('Z62_HOOK_FOCAL_VISIBILITY_BRIDGE', 0x100ffcf0, 'focal_length', 'reserved focal visibility bridge'),
    Resource('Z62_HOOK_DISPATCH_PRIMARY', 0xc1d02098, 'grid', 'primary GUI dispatch slot'),
    Resource('Z62_HOOK_DISPATCH_SECONDARY', 0xc1d0da44, 'grid', 'secondary GUI dispatch slot'),
    Resource('Z62_HOOK_LIVE_UPDATE', 0xc1821b6c, 'portrait/waveform/opengate', 'shared live GUI update chain'),
    Resource('Z62_HOOK_TOUCH', 0xc181da2c, 'portrait/waveform', 'shared touch callback slot'),
    Resource('Z62_HOOK_NAV', 0xc1824210, 'portrait', 'navigation hook slot array'),
    Resource('Z62_HOOK_I_MENU_SWITCH', 0xc1821a3c, 'portrait', 'i-menu app switch slot'),
    Resource('Z62_HOOK_I_MENU_UPDATE', 0xc1821a58, 'portrait', 'i-menu update callback'),
    Resource('Z62_HOOK_PICTURE_UPDATE', 0xc1823b78, 'portrait', 'picture setting update callback'),
    Resource('Z62_HOOK_COLOR_UPDATE', 0xc1823dcc, 'portrait', 'color setting update callback'),
    Resource('Z62_HOOK_COLOR_DETAIL_UPDATE', 0xc1824e78, 'portrait', 'color detail update callback'),
    Resource('Z62_HOOK_HIST_OBJECT', 0xc181f8cc, 'waveform', 'native histogram object slot'),
    Resource('Z62_HOOK_MOVIE_UI', 0xc296e254, 'movie', 'movie UI update callback'),
    Resource('Z62_HOOK_MOVIE_RECORD', 0xc1f5926c, 'movie/opengate', 'shared movie record callback chain'),
    Resource('Z62_HOOK_MOVIE_TASK', 0xc1f2d84c, 'movie_rotation', 'movie rotation task slot'),
    Resource('Z62_HOOK_MOVIE_CONTROL', 0xc1811550, 'movie_rotation', 'movie rotation control slot'),
    Resource('Z62_HOOK_MOVIE_SINK', 0xc1f2d598, 'raw12', 'movie sink callback table'),
    Resource('Z62_HOOK_OPENGATE_FRAME_LAYER', 0xc181d3b0, 'opengate', 'OpenGate frame layer slot'),
    Resource('Z62_HOOK_OPENGATE_ATLAS', 0xc18107b4, 'opengate', 'OpenGate icon atlas slot'),
    Resource('Z62_HOOK_OPENGATE_ICON_MAP', 0xc18107b8, 'opengate', 'OpenGate icon map slot'),
    Resource('Z62_HOOK_OPENGATE_GUARD_INPUT', 0xc1821a50, 'opengate', 'OpenGate preset guard input slot'),
    Resource('Z62_HOOK_RAW_MIPU', 0xc1801ed4, 'raw12', 'MIPU frame callback slot'),
    Resource('Z62_HOOK_SETUP_MENU', 0xc1853e24, 'menu', 'setup menu header'),
    Resource('Z62_HOOK_PHOTO_MENU', 0xc18556fc, 'waveform', 'photo shooting menu header'),
    Resource('Z62_HOOK_MOVIE_MENU', 0xc18526cc, 'waveform', 'movie shooting menu header'),
    Resource('Z62_HOOK_GRID_MENU_HEADER', 0xc18509a4, 'grid', 'native framing-grid page header'),
    Resource('Z62_HOOK_GRID_MENU_PAGE', 0xc2b9b58c, 'grid', 'native framing-grid page object'),
    Resource('Z62_HOOK_INFO_TEMPLATE', 0xc18553cc, 'info_page', 'battery info page template header'),
    Resource('Z62_HOOK_MOVIE_SIZE_MENU', 0xc1852744, 'opengate', 'movie frame-size menu header'),
)


def _check_unique(name: str, values: Iterable[tuple[str, int]]) -> None:
    seen: dict[int, str] = {}
    for macro, value in values:
        if value in seen:
            raise ValueError(f'duplicate {name} id {value:#x}: {seen[value]} and {macro}')
        seen[value] = macro


def validate_resources() -> None:
    _check_unique('text slot', ((item.macro, item.slot) for item in TEXT_ITEMS))
    _check_unique('row id', ((item.macro, item.value) for item in ROW_IDS))
    _check_unique('config key', ((item.macro, item.value) for item in CONFIG_KEYS))
    _check_unique('hook point', ((item.macro, item.value) for item in HOOK_POINTS))
    _check_unique('native text id', ((item.macro, item.value) for item in NATIVE_TEXT_IDS))
    slots = [item.slot for item in TEXT_ITEMS]
    if min(slots) < 0 or max(slots) > 299:
        raise ValueError('dynamic text slot outside 0..299')
    if len({item.slot for item in TEXT_ITEMS if 250 <= item.slot <= 254}) != 5:
        raise ValueError('grid slots 250..254 must be fully allocated')
    if any(250 <= item.slot <= 254 and item.owner != 'grid' for item in TEXT_ITEMS):
        raise ValueError('grid slot range owned by non-grid resource')
    if any(255 <= item.slot <= 260 for item in TEXT_ITEMS):
        raise ValueError('slots 255..260 are reserved for setup root rows')
    if len({item.slot for item in TEXT_ITEMS}) != len(TEXT_ITEMS):
        raise ValueError('text items must use unique slots')
    validate_config_keys()


def _config_value_valid(key: ConfigKey, value: int) -> bool:
    if key.kind == 'bool':
        return value in (0, 1)
    if key.kind == 'enum':
        if key.allowed:
            return value in key.allowed
        if key.minimum is not None and value < key.minimum:
            return False
        if key.maximum is not None and value > key.maximum:
            return False
    return True


def validate_config_keys() -> None:
    names: set[str] = set()
    for key in CONFIG_KEYS:
        if not key.macro.startswith('Z62_CFG_KEY_'):
            raise ValueError(f'config key macro must start with Z62_CFG_KEY_: {key.macro}')
        if not key.name or not key.name.replace('_', 'a').isalnum() or not key.name[0].isalpha():
            raise ValueError(f'invalid config key name: {key.name!r}')
        if not key.name.islower():
            raise ValueError(f'config key name must be lowercase: {key.name!r}')
        if key.name in names:
            raise ValueError(f'duplicate config key name: {key.name}')
        names.add(key.name)
        if key.kind not in ('bool', 'enum', 'u32'):
            raise ValueError(f'unknown config kind {key.kind!r} for {key.name}')
        if key.kind == 'enum':
            if key.allowed and (key.minimum is not None or key.maximum is not None):
                raise ValueError(f'{key.name}: use allowed or minimum/maximum, not both')
            if key.minimum is not None and key.maximum is not None and key.minimum > key.maximum:
                raise ValueError(f'{key.name}: invalid min/max range')
        elif key.allowed or key.minimum is not None or key.maximum is not None:
            raise ValueError(f'{key.name}: {key.kind} keys cannot declare a range')
        if not _config_value_valid(key, key.default):
            raise ValueError(f'{key.name}: default {key.default:#x} outside schema range')


def _c_u32(value: int) -> str:
    return f'{value}u' if value < 10 else f'{value:#x}u'


def _config_valid_expression(key: ConfigKey) -> str:
    if key.kind == 'bool':
        return 'value<=1u'
    if key.kind == 'enum':
        if key.allowed:
            return '(' + ' || '.join(f'value=={_c_u32(value)}' for value in key.allowed) + ')'
        parts = []
        if key.minimum is not None and key.minimum > 0:
            parts.append(f'value>={_c_u32(key.minimum)}')
        if key.maximum is not None:
            parts.append(f'value<={_c_u32(key.maximum)}')
        return ' && '.join(parts) if parts else '1'
    return '1'


def _render_config_header() -> str:
    validate_config_keys()
    lines = [
        '/* SPDX-License-Identifier: MIT',
        ' * Auto-generated by z62_extensions/tools/feature_table.py; do not edit.',
        ' */',
        '#ifndef Z62_CONFIG_SCHEMA_H',
        '#define Z62_CONFIG_SCHEMA_H',
        '#include "user_config.h"',
        '#include "resource_ids.h"',
        '',
        '/* Defaults and typed accessors for every persisted config key. */',
    ]
    for key in CONFIG_KEYS:
        lines.append(
            f'#define Z62_CFG_DEFAULT_{key.name.upper()} {_c_u32(key.default)}'
            f' /* {key.owner}: {key.note} */')
    lines.append('')
    for key in CONFIG_KEYS:
        default = f'Z62_CFG_DEFAULT_{key.name.upper()}'
        valid = f'z62_cfg_valid_{key.name}'
        condition = _config_valid_expression(key)
        valid_body = '1u' if condition == '1' else f'({condition}) ? 1u : 0u'
        lines += [
            f'static inline z62_u32 {valid}(z62_u32 value)',
            '{',
            f'    (void)value;',
            f'    return {valid_body};',
            '}',
            f'static inline z62_u32 z62_cfg_get_{key.name}(void)',
            '{',
        ]
        if key.kind == 'bool':
            lines.append(
                f'    return z62_user_config_get({key.macro},{default})!=0u ? 1u : 0u;')
        elif condition == '1':
            lines.append(f'    return z62_user_config_get({key.macro},{default});')
        else:
            lines += [
                f'    z62_u32 value=z62_user_config_get({key.macro},{default});',
                f'    return {valid}(value) ? value : {default};',
            ]
        lines += [
            '}',
            f'static inline z62_u32 z62_cfg_set_{key.name}(z62_u32 value)',
            '{',
        ]
        if condition != '1':
            lines.append(f'    if(!{valid}(value)) return 1u;')
        lines.append(f'    return z62_user_config_set({key.macro},value);')
        lines += ['}', '']
    lines += ['#endif', '']
    return '\n'.join(lines)


def _render_header() -> str:
    lines = [
        '/* SPDX-License-Identifier: MIT',
        ' * Auto-generated by z62_extensions/tools/feature_table.py; do not edit.',
        ' */',
        '#ifndef Z62_RESOURCE_IDS_H',
        '#define Z62_RESOURCE_IDS_H',
        '',
        '/* Shared resource allocations: keep all IDs unique within each section. */',
        '',
        '/* Dynamic menu text slots (0..299); setup root rows reserve 255..259 plus 260 with focal length. */',
        '#define Z62_TEXT_SLOT_SETUP_ROW_BASE 255u',
        '#ifdef Z62_FOCAL_LENGTH',
        '#define Z62_TEXT_SLOT_SETUP_ROW_COUNT 6u',
        '#define Z62_TEXT_SLOT_RAW_OFF Z62_TEXT_SLOT_SHARED_OFF',
        '#else',
        '#define Z62_TEXT_SLOT_SETUP_ROW_COUNT 5u',
        '#define Z62_TEXT_SLOT_RAW_OFF 260u',
        '#endif',
        '#define Z62_TEXT_SLOT_LIMIT 300u',
    ]
    for item in TEXT_ITEMS:
        text = '/'.join(item.texts).replace('*/', '* /')
        lines.append(f'#define {item.macro} {item.slot}u /* {item.owner} {item.page}: {text} */')
    lines += ['', '/* Native text table IDs. */',
              '#define Z62_NATIVE_TEXT_FACTORY_END 0x9e4u /* number of factory text IDs / end offset */']
    for item in NATIVE_TEXT_IDS:
        lines.append(f'#define {item.macro} {item.value:#x}u /* {item.owner}: {item.note} */')
    lines += ['', '/* Native menu row ids. */']
    for item in ROW_IDS:
        lines.append(f'#define {item.macro} {item.value:#x}u /* {item.owner}: {item.note} */')
    lines += ['', '/* Persistent user-config keys. */', '#define Z62_CFG_KEY_PROFILE_COUNT 25u']
    for item in CONFIG_KEYS:
        lines.append(f'#define {item.macro} {item.value:#x}u /* {item.owner}: {item.note} */')
    lines += ['', '/* Firmware hook points and patched menu headers/slots. */']
    for item in HOOK_POINTS:
        lines.append(f'#define {item.macro} {item.value:#x}u /* {item.owner}: {item.note} */')
    lines += ['', '#endif', '']
    return '\n'.join(lines)


def validate_plugins() -> None:
    seen_files: set[str] = set()
    for item in PLUGIN_FILES:
        if item.path in seen_files:
            raise ValueError(f'duplicate plugin file: {item.path}')
        seen_files.add(item.path)
        if not (ROOT / 'plugins' / item.path).is_file():
            raise ValueError(f'missing plugin file: {item.path}')
    seen_entries: set[tuple[str, str]] = set()
    for entry in PLUGIN_ENTRIES:
        if entry.phase not in PLUGIN_PHASES:
            raise ValueError(f'unknown plugin phase {entry.phase!r} for {entry.function}')
        if not entry.function.startswith('z62_plugin_'):
            raise ValueError(f'plugin entry must use z62_plugin_* naming: {entry.function}')
        key = (entry.phase, entry.function)
        if key in seen_entries:
            raise ValueError(f'duplicate plugin entry: {entry.function} in {entry.phase}')
        seen_entries.add(key)
        for cleanup_condition, cleanup_function in entry.cleanups:
            if not cleanup_condition.strip() or not cleanup_function.startswith('z62_plugin_'):
                raise ValueError(f'invalid cleanup entry for {entry.function}')


def _condition_lines(condition: str) -> tuple[str, str] | None:
    condition = condition.strip()
    if not condition or condition == '1':
        return None
    return f'#if {condition}', '#endif'


def _render_plugins_header() -> str:
    validate_plugins()
    lines = [
        '/* SPDX-License-Identifier: MIT',
        ' * Auto-generated by z62_extensions/tools/feature_table.py; do not edit.',
        ' */',
        '#ifndef Z62_PLUGINS_GENERATED_H',
        '#define Z62_PLUGINS_GENERATED_H',
        '',
        '#ifdef Z62_FOCAL_LENGTH',
        '#define Z62_FOCAL_ROWS 1',
        '#else',
        '#define Z62_FOCAL_ROWS 0',
        '#endif',
        '#include "plugin.h"',
        '',
        '/* Plugin files: include order is the single-translation-unit dependency order. */',
    ]
    for item in PLUGIN_FILES:
        guard = _condition_lines(item.condition)
        if guard:
            lines.append(f'{guard[0]} /* {item.owner} */')
        lines.append(f'#include "{item.path}"')
        if guard:
            lines.append(guard[1])
    lines.append('')
    for phase in PLUGIN_PHASES:
        entries = [entry for entry in PLUGIN_ENTRIES if entry.phase == phase]
        lines += [
            f'static z62_u32 z62_plugins_{phase}(const struct z62_api *api)',
            '{',
            '    z62_u32 result=0u;',
            '    (void)api;',
            '    (void)result;',
        ]
        for entry in entries:
            guard = _condition_lines(entry.condition)
            if guard:
                lines.append(guard[0])
            lines.append(f'    result={entry.function}(api);')
            tail = f'{entry.error_base:#x}u+result' if entry.error_base else 'result'
            if entry.cleanups:
                lines.append('    if(result) {')
                for cleanup_condition, cleanup_function in entry.cleanups:
                    cleanup_guard = _condition_lines(cleanup_condition)
                    if cleanup_guard:
                        lines.append(cleanup_guard[0])
                    lines.append(f'        {cleanup_function}();')
                    if cleanup_guard:
                        lines.append(cleanup_guard[1])
                lines.append(f'        return {tail};')
                lines.append('    }')
            else:
                lines.append(f'    if(result) return {tail};')
            if guard:
                lines.append(guard[1])
        lines += ['    return 0u;', '}', '']
    lines += ['#endif', '']
    return '\n'.join(lines)


def render_resource_header() -> str:
    validate_resources()
    return _render_header()


def write_resource_header() -> bool:
    content = render_resource_header()
    old = HEADER.read_text(encoding='utf-8') if HEADER.exists() else None
    if old == content:
        return False
    HEADER.write_text(content, encoding='utf-8')
    return True


def check_resource_header() -> None:
    content = render_resource_header()
    if not HEADER.exists() or HEADER.read_text(encoding='utf-8') != content:
        raise SystemExit('sdk/resource_ids.h is stale; run: python3 z62_extensions/tools/feature_table.py --write')


def render_config_header() -> str:
    return _render_config_header()


def write_config_header() -> bool:
    content = render_config_header()
    old = CONFIG_HEADER.read_text(encoding='utf-8') if CONFIG_HEADER.exists() else None
    if old == content:
        return False
    CONFIG_HEADER.write_text(content, encoding='utf-8')
    return True


def check_config_header() -> None:
    content = render_config_header()
    if not CONFIG_HEADER.exists() or CONFIG_HEADER.read_text(encoding='utf-8') != content:
        raise SystemExit(
            'sdk/config_schema.h is stale; run: python3 z62_extensions/tools/feature_table.py --write')


def render_plugins_header() -> str:
    return _render_plugins_header()


def write_plugins_header() -> bool:
    content = render_plugins_header()
    old = PLUGIN_HEADER.read_text(encoding='utf-8') if PLUGIN_HEADER.exists() else None
    if old == content:
        return False
    PLUGIN_HEADER.write_text(content, encoding='utf-8')
    return True


def check_plugins_header() -> None:
    content = render_plugins_header()
    if not PLUGIN_HEADER.exists() or PLUGIN_HEADER.read_text(encoding='utf-8') != content:
        raise SystemExit(
            'plugins/plugins.generated.h is stale; run: python3 z62_extensions/tools/feature_table.py --write')


def write_generated_headers() -> bool:
    resource_changed = write_resource_header()
    config_changed = write_config_header()
    plugins_changed = write_plugins_header()
    return resource_changed or config_changed or plugins_changed


def check_generated_headers() -> None:
    check_resource_header()
    check_config_header()
    check_plugins_header()


def _feature_active(feature: Feature, values: dict) -> bool:
    value = values.get(feature.dest)
    if feature.kind == 'option':
        if value is None or value is False:
            return False
        if feature.default is not None:
            return value != feature.default
        if feature.dest == 'write_bench_volume':
            return value != 'auto'
        return True
    return bool(value)


def validate_profiles() -> None:
    for name, features in PROFILES.items():
        if not features:
            raise ValueError(f'profile {name!r} has no features')
        for key in features:
            if key not in FEATURE_BY_KEY:
                raise ValueError(f'profile {name!r} references unknown feature {key!r}')
        for key in PROFILE_OPTIONS.get(name, {}):
            if key not in FEATURE_BY_KEY:
                raise ValueError(f'profile {name!r} references unknown option {key!r}')


def resolve_features(values: dict) -> set[str]:
    """Return active feature keys after profile selection and implications."""
    active = {f.key for f in FEATURES if _feature_active(f, values)}
    profile = values.get('profile')
    if profile:
        active.update(PROFILES.get(profile, ()))
    changed = True
    while changed:
        changed = False
        for key in list(active):
            feature = FEATURE_BY_KEY[key]
            for implied in feature.implies:
                if implied not in active and implied in FEATURE_BY_KEY:
                    active.add(implied)
                    changed = True
    return active


def validate_configuration(values: dict) -> list[str]:
    """Return human-readable dependency/conflict errors for a parsed build config."""
    profile = values.get('profile')
    if profile and profile not in PROFILES:
        return [f'unknown profile: {profile}']
    active = resolve_features(values)
    errors: list[str] = []
    exclusive: dict[str, list[str]] = {}
    reported_conflicts: set[tuple[str, str]] = set()
    for key in sorted(active):
        feature = FEATURE_BY_KEY[key]
        for required in feature.requires:
            if required not in active:
                errors.append(f'{feature.flags[0]} requires {FEATURE_BY_KEY[required].flags[0]}')
        if feature.requires_any and not any(required in active for required in feature.requires_any):
            choices = ' or '.join(FEATURE_BY_KEY[required].flags[0]
                                  for required in feature.requires_any if required in FEATURE_BY_KEY)
            errors.append(f'{feature.flags[0]} requires one of {choices}')
        for required_off in feature.requires_inactive:
            if required_off in active:
                errors.append(f'{feature.flags[0]} cannot be used with {FEATURE_BY_KEY[required_off].flags[0]}')
        for conflict in feature.conflicts:
            if conflict in active and conflict != key:
                pair = tuple(sorted((key, conflict)))
                if pair not in reported_conflicts:
                    reported_conflicts.add(pair)
                    errors.append(f'{feature.flags[0]} conflicts with {FEATURE_BY_KEY[conflict].flags[0]}')
        if feature.exclusive_group:
            exclusive.setdefault(feature.exclusive_group, []).append(key)
        if feature.minimum is not None or feature.maximum is not None:
            value = values.get(feature.dest)
            if value is not None and not isinstance(value, bool):
                if feature.minimum is not None and value < feature.minimum:
                    errors.append(f'{feature.flags[0]} must be {feature.minimum}..{feature.maximum}')
                elif feature.maximum is not None and value > feature.maximum:
                    errors.append(f'{feature.flags[0]} must be {feature.minimum}..{feature.maximum}')
    for group in sorted(exclusive):
        keys = sorted(exclusive[group])
        if len(keys) > 1:
            flags = ' and '.join(FEATURE_BY_KEY[key].flags[0] for key in keys)
            errors.append(f'{flags} are mutually exclusive')
    return errors


def has_selected_feature(values: dict) -> bool:
    """Return whether the configuration has an explicit feature or the config service."""
    if not values.get('no_module_config'):
        return True
    active = resolve_features(values)
    return any(FEATURE_BY_KEY[key].kind not in ('option', 'build') for key in active)


def validate_feature_table() -> None:
    keys = {feature.key for feature in FEATURES}
    if len(keys) != len(FEATURES):
        raise ValueError('duplicate feature key')
    for feature in FEATURES:
        if not feature.flags or not all(flag.startswith('--') for flag in feature.flags):
            raise ValueError(f'{feature.key}: invalid flags')
        if not feature.dest:
            raise ValueError(f'{feature.key}: missing dest')
        if feature.group not in GROUPS:
            raise ValueError(f'{feature.key}: unknown group {feature.group!r}')
        for target in feature.requires + feature.requires_any + feature.requires_inactive + feature.conflicts + feature.implies:
            if target not in keys:
                raise ValueError(f'{feature.key}: unknown feature reference {target!r}')
        if feature.exclusive_group and not feature.exclusive_group.isidentifier():
            raise ValueError(f'{feature.key}: invalid exclusive_group')
        if feature.minimum is not None and feature.maximum is not None and feature.minimum > feature.maximum:
            raise ValueError(f'{feature.key}: invalid option range')


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--write', action='store_true',
                        help='write sdk/resource_ids.h, sdk/config_schema.h and plugins/plugins.generated.h from the table')
    parser.add_argument('--check', action='store_true',
                        help='verify generated headers are in sync')
    parser.add_argument('--list-features', action='store_true', help='print the declarative feature table')
    args = parser.parse_args()
    validate_resources()
    validate_plugins()
    validate_profiles()
    validate_feature_table()
    if args.write:
        resource_changed = write_resource_header()
        config_changed = write_config_header()
        plugins_changed = write_plugins_header()
        print('resource_ids.h updated' if resource_changed else 'resource_ids.h already up to date')
        print('config_schema.h updated' if config_changed else 'config_schema.h already up to date')
        print('plugins.generated.h updated' if plugins_changed else 'plugins.generated.h already up to date')
    if args.check:
        check_generated_headers()
        print('generated headers are in sync')
    if args.list_features:
        for feature in FEATURES:
            req = ','.join(feature.requires) or '-'
            conf = ','.join(feature.conflicts) or '-'
            print(f'{feature.key}\t{feature.flags[0]}\tgroup={feature.group}\trequires={req}\tconflicts={conf}')


if __name__ == '__main__':
    main()
