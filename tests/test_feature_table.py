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
            if flag not in ('--output', '--force'):
                flags.add(flag)
        if dest not in ('output', 'force'):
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


if __name__ == '__main__':
    unittest.main()
