import ast
import re
import sys
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
TOOLS = ROOT / 'z62_extensions' / 'tools'
sys.path.insert(0, str(TOOLS))
import feature_table


def build_cli_dests_and_flags():
    tree = ast.parse((TOOLS / 'build.py').read_text(encoding='utf-8'))
    dests, flags = set(), set()
    for node in ast.walk(tree):
        if not (isinstance(node, ast.Call) and isinstance(node.func, ast.Attribute)
                and node.func.attr == 'add_argument'):
            continue
        args = [a.value for a in node.args if isinstance(a, ast.Constant)
                and isinstance(a.value, str) and a.value.startswith('--')]
        if not args:
            continue
        dest = None
        for kw in node.keywords:
            if kw.arg == 'dest' and isinstance(kw.value, ast.Constant):
                dest = kw.value.value
        if dest is None:
            dest = args[0].lstrip('-').replace('-', '_')
        for flag in args:
            if flag not in ('--output', '--force', '--profile'):
                flags.add(flag)
        if dest not in ('output', 'force', 'profile'):
            dests.add(dest)
    return dests, flags


class FeatureTableTests(unittest.TestCase):
    def test_feature_table_covers_every_build_flag(self):
        dests, flags = build_cli_dests_and_flags()
        table_dests = {feature.dest for feature in feature_table.FEATURES}
        table_flags = {flag for feature in feature_table.FEATURES for flag in feature.flags}
        self.assertEqual(sorted(dests - table_dests), [])
        self.assertEqual(sorted(table_dests - dests), [])
        self.assertEqual(sorted(flags - table_flags), [])
        self.assertEqual(sorted(table_flags - flags), [])

    def test_resources_are_unique_and_in_range(self):
        feature_table.validate_resources()
        slots = [item.slot for item in feature_table.TEXT_ITEMS]
        self.assertEqual(len(slots), len(set(slots)))
        self.assertEqual(min(slots), 250)
        self.assertEqual(max(slots), 299)

    def test_generated_resource_header_is_in_sync(self):
        self.assertEqual(
            (ROOT / 'z62_extensions' / 'sdk' / 'resource_ids.h').read_text(encoding='utf-8'),
            feature_table.render_resource_header(),
        )

    def test_generated_plugin_header_is_in_sync(self):
        feature_table.validate_plugins()
        self.assertEqual(
            (ROOT / 'z62_extensions' / 'plugins' / 'plugins.generated.h').read_text(encoding='utf-8'),
            feature_table.render_plugins_header(),
        )
        self.assertTrue(any(e.phase == 'preconfig' for e in feature_table.PLUGIN_ENTRIES))
        self.assertTrue(any(e.phase == 'install' for e in feature_table.PLUGIN_ENTRIES))

    def test_generated_config_header_is_in_sync(self):
        feature_table.validate_config_keys()
        self.assertEqual(
            (ROOT / 'z62_extensions' / 'sdk' / 'config_schema.h').read_text(encoding='utf-8'),
            feature_table.render_config_header(),
        )
        for key in feature_table.CONFIG_KEYS:
            self.assertTrue(key.macro.startswith('Z62_CFG_KEY_'))
            self.assertIn(f'z62_cfg_get_{key.name}', feature_table.render_config_header())
            self.assertIn(f'z62_cfg_set_{key.name}', feature_table.render_config_header())

    def test_config_access_is_centralized(self):
        pattern = re.compile(r'\bz62_user_config_(get|set)\s*\(')
        for path in list((ROOT / 'z62_extensions' / 'plugins').glob('*.c')) + \
                list((ROOT / 'z62_extensions' / 'plugins').glob('*.h')):
            if path.name == 'plugins.generated.h':
                continue
            self.assertIsNone(pattern.search(path.read_text(encoding='utf-8')), str(path))
        self.assertIsNone(pattern.search(
            (ROOT / 'z62_extensions' / 'sdk' / 'config.h').read_text(encoding='utf-8')))

    def test_configuration_validation_examples(self):
        def features(**kwargs):
            base = {feature.dest: False for feature in feature_table.FEATURES}
            base.update(kwargs)
            return base

        self.assertFalse(feature_table.validate_configuration(
            features(raw12_video=True, opengate=True)))
        self.assertTrue(feature_table.validate_configuration(
            features(opengate=True)))
        self.assertTrue(feature_table.validate_configuration(
            features(raw12_video=True, menu_page_diag=True)))
        self.assertTrue(feature_table.validate_configuration(
            features(menu_snapshot_diag=True)))
        self.assertFalse(feature_table.validate_configuration(
            features(menu_snapshot_diag=True, no_module_config=True)))
        self.assertTrue(feature_table.validate_configuration(
            features(grid_direct_test=True)))
        self.assertTrue(feature_table.validate_configuration(
            features(grid=True, grid_direct_test=True, grid_direct_off=True, grid_probe=True)))

    def test_cfb_warmup_is_opt_in(self):
        flag = 'raw12_video_cfb_warmup_probe'
        for name in ('nightly', 'release'):
            self.assertNotIn(flag, feature_table.resolve_features({'profile': name}))
        values = dict(profile='release', raw12_video_large_slots=True, raw12_video_class_pool=True)
        values[flag] = True
        self.assertTrue(feature_table.validate_configuration(values))
        values['raw12_video_startup_probe'] = True
        self.assertFalse(feature_table.validate_configuration(values))
        for conflict in ('uhd_two_slot_probe', 'uhd_class45_probe', 'pool_probe', 'write_bench', 'standby_test'):
            self.assertTrue(feature_table.validate_configuration({**values, 'raw12_video_' + conflict: True}))

    def test_uhd_9mb_probe_is_cold_and_opt_in(self):
        flag = 'raw12_video_uhd_9mb_probe'
        for profile in ('nightly', 'release'):
            self.assertNotIn(flag, feature_table.resolve_features({'profile': profile}))
        values = dict(profile='release', raw12_video_large_slots=True, raw12_video_class_pool=True)
        values[flag] = True
        self.assertTrue(feature_table.validate_configuration(values))
        values['raw12_video_startup_probe'] = True
        self.assertFalse(feature_table.validate_configuration(values))
        for conflict in ('cfb_warmup_probe', 'uhd_two_slot_probe', 'uhd_class45_probe',
                         'pool_probe', 'write_bench', 'standby_test'):
            self.assertTrue(feature_table.validate_configuration({**values, 'raw12_video_' + conflict: True}))

    def test_uhd_two_slot_probe_is_opt_in(self):
        flag = 'raw12_video_uhd_two_slot_probe'
        for name in ('nightly', 'release'):
            self.assertNotIn(flag, feature_table.resolve_features({'profile': name}))
        self.assertTrue(feature_table.validate_configuration({flag: True}))
        values = dict(profile='release', raw12_video_large_slots=True, raw12_video_class_pool=True)
        values[flag] = True
        self.assertFalse(feature_table.validate_configuration(values))
        self.assertTrue(feature_table.validate_configuration(dict(values, raw12_video_write_bench=True)))

    def test_class45_probe_requires_two_slot_diagnostics(self):
        flag = 'raw12_video_uhd_class45_probe'
        for profile in ('nightly', 'release'):
            self.assertNotIn(flag, feature_table.resolve_features(dict(profile=profile)))
        self.assertTrue(feature_table.validate_configuration({flag: True}))
        values = dict(profile='release', raw12_video_large_slots=True, raw12_video_class_pool=True)
        values[flag] = True
        self.assertIn('raw12_video_uhd_two_slot_probe', feature_table.resolve_features(values))
        self.assertFalse(feature_table.validate_configuration(values))
        self.assertTrue(feature_table.validate_configuration(dict(values, raw12_video_write_bench=True)))

    def test_profiles_are_valid_and_resolve_features(self):
        feature_table.validate_profiles()
        self.assertIn('nightly', feature_table.PROFILES)
        self.assertIn('release', feature_table.PROFILES)
        nightly = feature_table.resolve_features({'profile': 'nightly'})
        release = feature_table.resolve_features({'profile': 'release'})
        for active in (nightly, release):
            self.assertTrue(active <= set(feature_table.FEATURE_BY_KEY))
            self.assertIn('raw12_video', active)
            self.assertIn('raw12_video_direct_source', active)
            self.assertIn('raw12_video_uhd_10mb', active)
            self.assertNotIn('raw12_video_tear_probe', active)
            self.assertNotIn('raw12_video_pool_probe', active)
            self.assertIn('portrait', active)
            self.assertIn('waveform', active)
        self.assertFalse(feature_table.FEATURE_BY_KEY['raw12_video_direct_source'].experimental)
        self.assertFalse(feature_table.FEATURE_BY_KEY['raw12_video_uhd_10mb'].experimental)
        for profile in ('nightly', 'release'):
            cfg = dict(profile=profile, raw12_video_large_slots=True, raw12_video_class_pool=True)
            self.assertFalse(feature_table.validate_configuration(cfg))
            self.assertTrue(feature_table.validate_configuration(dict(cfg, raw12_video_large_slots=False)))
            self.assertTrue(feature_table.validate_configuration(dict(cfg, raw12_video_class_pool=False)))
        self.assertIn('raw12_video_startup_probe', nightly)
        self.assertNotIn('raw12_video_startup_probe', release)
        self.assertTrue(feature_table.validate_configuration(dict(raw12_video_startup_probe=True)))
        self.assertIn('opengate', nightly)
        self.assertIn('opengate_mov', nightly)
        self.assertNotIn('opengate', release)
        self.assertNotIn('opengate_mov', release)
        self.assertTrue(feature_table.FEATURE_BY_KEY['opengate'].experimental)
        self.assertTrue(feature_table.FEATURE_BY_KEY['opengate_mov'].experimental)
        self.assertTrue(feature_table.validate_configuration({'profile': 'unknown'}))

    def test_focal_length_profiles_and_constraints(self):
        self.assertIn('focal_length', feature_table.resolve_features({'profile': 'nightly'}))
        self.assertNotIn('focal_length', feature_table.resolve_features({'profile': 'release'}))
        flags = {'focal_length': True}
        self.assertFalse(feature_table.validate_configuration(flags))
        self.assertTrue({'portrait', 'portrait_live_invalidate_probe_hook'}
                        <= feature_table.resolve_features(flags))
        key = next(k for k in feature_table.CONFIG_KEYS if k.name == 'focal_length')
        self.assertEqual((key.kind, key.default, key.value), ('bool', 0, 0x464f4331))
        for other in ('no_module_config', 'focus_probe', 'menu_page_diag', 'raw_menu_test'):
            with self.subTest(other=other):
                self.assertTrue(feature_table.validate_configuration({**flags, other: True}))

    def test_migrated_dependency_and_group_rules(self):
        def config(**kwargs):
            values = {feature.dest: False for feature in feature_table.FEATURES}
            values.update({
                'raw12_video_write_chunk': 2097152,
                'write_bench_volume': 'auto',
                'raw12_hook_priority': 0,
                'raw12_hook_core': 1,
                'raw12_card_priority': 0,
                'raw12_card_core': 1,
                'grid_direct_style': None,
                'raw12_video_class_pool': True,
                'raw12_video_large_slots': True,
                'raw12_video_hash_accept': True,
            })
            values.update(kwargs)
            return values

        invalid = [
            dict(battery_percent=True, no_module_config=True),
            dict(write_latency_bench=True, write_bench=True),
            dict(write_latency_bench=True, write_bench_4k24=True),
            dict(grid_2x2=True),
            dict(grid_qemu_test=True),
            dict(grid_probe=True),
            dict(grid=True, grid_direct_test=True),
            dict(grid=True, grid_probe=True, grid_direct_test=True, grid_direct_off=True),
            dict(grid=True, grid_probe=True, grid_direct_test=True, grid_direct_style=5),
            dict(grid_direct_style=0),
            dict(write_bench_volume='A'),
            dict(raw12_video_write_chunk=1048576),
            dict(raw12_video_mxic_test=True),
            dict(raw12_video_hplus_table=True, raw12_video=True),
            dict(raw12_hook_core=2),
            dict(raw12_card_core=2),
            dict(raw12_hook_priority=8),
            dict(raw12_video_standby_test=True),
            dict(raw12_standby_probe=True, write_bench=True),
            dict(opengate=True),
            dict(opengate_mov=True, raw12_video=True),
            dict(portrait=True, portrait_draw_hook=True, portrait_nav_hook=True),
            dict(menu_page_diag=True, menu_snapshot_diag=True),
            dict(menu_page_diag=True, portrait=True),
            dict(menu_sdk_test=True),
            dict(portrait_popup_diag=True, raw12_video=True),
            dict(raw_menu_test=True, raw12_video=True),
            dict(raw12_video=True, raw12_video_tear_probe=True, raw12_video_direct_source=True),
            dict(raw12_video=True, raw12_video_tear_probe=True, raw12_video_source_trace=True),
            dict(raw12_video=True, raw12_video_tear_probe=True, raw12_video_source_trace=True,
                 raw12_video_direct_source=True, raw12_video_write_bench=True),
            dict(raw12_video=True, raw12_video_uhd_10mb=True),
            dict(raw12_video=True, raw12_video_direct_source=True, raw12_video_uhd_10mb=True,
                 raw12_video_large_slots=False),
            dict(raw12_video=True, raw12_video_direct_source=True, raw12_video_uhd_10mb=True,
                 raw12_video_class_pool=False),
            dict(raw12_video_direct_source=True, raw12_video_10bit=True),
            dict(raw12_video_direct_source=True, raw12_video_no_preview_ring=True),
            dict(raw_menu_test=True, menu_page_diag=True),
        ]
        for values in invalid:
            self.assertTrue(feature_table.validate_configuration(config(**values)), values)

        valid = [
            dict(),
            dict(write_bench_4k24=True),
            dict(grid=True, grid_probe=True, grid_direct_test=True, grid_direct_style=4),
            dict(write_bench_volume='A', write_zrv_bench=True),
            dict(raw12_video_write_chunk=1048576, raw12_video=True),
            dict(raw12_hook_core=2, raw12_video=True),
            dict(raw12_hook_priority=8, write_zrv_bench=True),
            dict(raw12_video_hplus_table=True, raw12_video=True, raw12_video_mxic_test=True),
            dict(raw12_video=True, raw12_video_direct_source=True, raw12_video_uhd_10mb=True),
            dict(raw12_video=True, raw12_video_direct_source=True,
                 raw12_video_source_trace=True, raw12_video_tear_probe=True),
            dict(raw12_video_direct_source=True, raw12_video=True),
            dict(portrait=True, portrait_draw_hook=True),
            dict(menu_sdk_test=True, no_module_config=True),
            dict(opengate_mov=True, raw12_video=True, opengate=True),
        ]
        for values in valid:
            self.assertFalse(feature_table.validate_configuration(config(**values)), values)

    def test_groups_are_declared_and_used(self):
        feature_table.validate_feature_table()
        self.assertTrue(feature_table.GROUPS)
        for feature in feature_table.FEATURES:
            self.assertIn(feature.group, feature_table.GROUPS)
        self.assertTrue(feature_table.has_selected_feature({feature.dest: False for feature in feature_table.FEATURES}))
        bare = {feature.dest: False for feature in feature_table.FEATURES}
        bare['no_module_config'] = True
        self.assertFalse(feature_table.has_selected_feature(bare))


if __name__ == '__main__':
    unittest.main()
