"""Check the source inventory without requiring an ARM compiler."""
import re
import unittest
from pathlib import Path

CATALOG = Path(__file__).resolve().parents[1] / 'z62_extensions/sdk/menu_labels.def'


def rows():
    pattern = r'LABEL\((\d{2}),([A-Z_]+),"([^"]+)","([^"]+)","([^"]+)"\)'
    for line in CATALOG.read_text(encoding='utf-8').splitlines():
        if line.startswith('LABEL('):
            yield re.fullmatch(pattern, line).groups()


class MenuLabels(unittest.TestCase):
    def test_catalog(self):
        items = list(rows())
        numbers = [int(n) for n, *_ in items if n != '00']
        self.assertEqual(sorted(numbers), list(range(1, 55)))
        self.assertEqual(len(set(item[1] for item in items)), len(items))
        for _, key, en, cn, tw in items:
            self.assertTrue(en.isascii(), key)
            for label in (en, cn, tw):
                self.assertEqual(label, label.strip())
                self.assertLessEqual(len(label.encode('utf-16le')), 50, key)

    def test_raw_index_order(self):
        keys = [row[1] for row in rows()]
        for group in (['CARD_AUTO', 'CARD_A', 'CARD_B'], ['MOV_OFF', 'MOV_ON']):
            first = keys.index(group[0])
            self.assertEqual(keys[first:first + len(group)], group)
