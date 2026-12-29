"""Source inventory checks for the menu label catalog (no ARM compiler needed)."""
import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
CATALOG = ROOT / 'z62_extensions/sdk/menu_labels.def'
LABELS = ROOT / 'z62_extensions/sdk/feature_labels.h'
ROW = re.compile(r'LABEL\((\d{2}),([A-Z0-9_]+),"([^"]*)","([^"]*)","([^"]*)"\)')
LONG_OK = ('INFO_AUTHOR', 'INFO_URL', 'INFO_DISC1', 'INFO_DISC2')


def rows():
    items = []
    for line in CATALOG.read_text(encoding='utf-8').splitlines():
        if not line.startswith('LABEL('):
            continue
        match = ROW.fullmatch(line)
        if match is None:
            raise AssertionError(f'unparsable catalog row: {line}')
        items.append(match.groups())
    return items


class MenuLabels(unittest.TestCase):
    def test_catalog_numbering(self):
        items = rows()
        numbers = [int(number) for number, *_ in items if number != '00']
        self.assertEqual(sorted(numbers), list(range(1, 55)))
        keys = [key for _, key, *_ in items]
        self.assertEqual(len(set(keys)), len(keys))

    def test_catalog_text(self):
        for _, key, en, cn, tw in rows():
            self.assertTrue(en.isascii(), key)
            for label in (en, cn, tw):
                self.assertEqual(label, label.strip(), key)
                limit = 100 if key in LONG_OK else 50
                self.assertLessEqual(len(label.encode('utf-16le')), limit, key)

    def test_adjacent_option_groups(self):
        keys = [key for _, key, *_ in rows()]
        for group in (['CARD_AUTO', 'CARD_A', 'CARD_B'], ['MOV_OFF', 'MOV_ON']):
            first = keys.index(group[0])
            self.assertEqual(keys[first:first + len(group)], group)

    def test_info_rows_are_contiguous(self):
        keys = [key for _, key, *_ in rows()]
        info = ['INFO_TITLE', 'INFO_AUTHOR', 'INFO_URL', 'INFO_DISC1', 'INFO_DISC2',
                'INFO_BLANK1', 'INFO_BLANK2']
        first = keys.index(info[0])
        self.assertEqual(keys[first:first + len(info)], info)

    def test_current_feature_rows_are_wired(self):
        self.assertIn('LABEL(00,RAW_LOG,"RAW LOG(REC)","RAW LOG(REC)","RAW LOG(REC)")',
                      CATALOG.read_text(encoding='utf-8'))
        config = (ROOT / 'z62_extensions/plugins/module_config.h').read_text(encoding='utf-8')
        self.assertIn('#define MODULE_CONFIG_HIST_OPT_RAW_LOG_SLOT Z62_LABEL_RAW_LOG', config)
        self.assertIn('z62_localize_row(module_config_menu.rows[focal_row],Z62_LABEL_FOCAL);',
                      config)


class LabelStorage(unittest.TestCase):
    def test_dynamic_area_reservation(self):
        source = LABELS.read_text(encoding='utf-8')
        self.assertIn('#define Z62_LABEL_STOCK_END 0x9e4u', source)
        self.assertIn('Z62_LABEL_DYNAMIC_GAP = Z62_LABEL_END', source)
        self.assertIn('Z62_LABEL_TOTAL_END = Z62_LABEL_DYNAMIC_FIRST + Z62_LABEL_DYNAMIC_ROWS', source)
        for symbol in ('z62_labels_dynamic_id', 'z62_labels_set_dynamic',
                       'z62_labels_clear_dynamic', 'z62_labels_dynamic_style',
                       'z62_localize_row'):
            self.assertIn(symbol, source)

    def test_locale_roots_match_runtime_table(self):
        source = LABELS.read_text(encoding='utf-8')
        for address in ('0x116c1ffcu', '0x11081940u', '0x116c1f6cu', '0x116c208cu', '0xc1d60b68u'):
            self.assertIn(address, source)
        font = (ROOT / 'z62_extensions/sdk/menu_golden_font.h').read_text(encoding='utf-8')
        self.assertIn('Z62_FONT_FACES_ADDR 0x10c10bbcu', font)
        self.assertIn('Z62_FONT_GROUPS_ADDR 0x1094c048u', font)


if __name__ == '__main__':
    unittest.main()
