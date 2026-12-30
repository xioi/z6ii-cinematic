import struct
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from analyze_zrv_source import analyze, capture_matches, read_trace, tear_blocks
from zrv_to_dng import PAGE_BYTES, Z62_TARGET, ZRV_FRAME_MAGIC, ZRV_MAGIC


class DirectSourceTraceTest(unittest.TestCase):
    def trace_bytes(self, result, tagged, queue, probe=True):
        words = 92 if queue else 90
        header = [0] * words
        header[:17] = [0x31545352, 24 if queue else 22, words * 4, 1, 0, 48000000,
                       9, 1, 1, 1, 0, 0, 20, 0, 0, 10, 4]
        row = [0] * words
        row[:16] = [10, 0xfffffff0, 0, 0x1000, 0, 0, 32, 0x84000000, 11, 11,
                    176, 11, 0, result, 1, 1]
        row[30] = row[33] = 3
        row[48:58] = [6 if result == 0x3307 else 14, 0, 80, 128, 1, 200, 248, 0, 0, 1234]
        if tagged:
            row[-17:-10] = [12, 1, 2, 3, 1, 9, 3]
            row[-7] = 32
        if result == 0x330c and tagged:
            row[52] = 0x42192c02
            row[-7] = 64 if probe else 32
            row[-9] = 0x3f0040
            row[-1] = 0x070701
        return struct.pack(f'<{words * 2}I', *header, *row)

    def trace(self, result, tagged, queue, probe=True):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / 'trace.RST'
            path.write_bytes(self.trace_bytes(result, tagged, queue, probe))
            return read_trace(path)

    def test_v13_review_requires_matching_payload_size(self):
        data = bytearray(2 * PAGE_BYTES)
        struct.pack_into('<16I', data, 0, ZRV_MAGIC, 13, Z62_TARGET, 64,
                         3840, 2160, 5760, 12, 30000, 1001, 0x02010100, 3840, 2160, 0, 0, 12)
        with tempfile.TemporaryDirectory() as tmp:
            zrv = Path(tmp) / 'clip.ZRV'
            rst = zrv.with_suffix('.RST')
            rst.write_bytes(self.trace_bytes(0x330c, True, True, probe=False))
            for size, expected in ((1234, [1]), (1235, [])):
                with self.subTest(size=size):
                    struct.pack_into('<4I44xI', data, PAGE_BYTES, ZRV_FRAME_MAGIC, 64, size, 1, 1)
                    zrv.write_bytes(data)
                    report = analyze(zrv, rst)
                    self.assertEqual(report['review_ordinals'], expected)
                    self.assertEqual(report['matched_valid_frames'], len(expected))

    def test_writer_limit_and_stop_cause(self):
        for queue in (True, False):
            data = bytearray(self.trace_bytes(0x330c, True, queue))
            struct.pack_into('<I', data, 64 + 51 * 4, 0x31544852)
            struct.pack_into('<10I', data, 64 + 64 * 4, 1, 0xffff0000, 0, 0, 0,
                             48000000 - 65536, 48000000, 0, 74, 0)
            with tempfile.TemporaryDirectory() as tmp:
                path = Path(tmp) / 'trace.RST'
                path.write_bytes(data)
                legacy, _ = read_trace(path)
                self.assertNotIn('movie_writer_limit_ms_at_start', legacy)
                self.assertIn('dma_wide', legacy)
                self.assertEqual(legacy['stop_cause'], 'movie_inactive')
                self.assertEqual(legacy['elapsed_from_start_ms']['close_entered'], 1000)
                struct.pack_into('<2I', data, 64 + 56 * 4, 0x31524c4d, 1799000)
                path.write_bytes(data)
                trace, _ = read_trace(path)
                self.assertEqual(trace['movie_writer_limit_ms_at_start'], 1799000)
                self.assertNotIn('dma_wide', trace)

    def test_review_frame(self):
        for queue in (False, True):
            trace, rows = self.trace(0x330c, True, queue)
            self.assertEqual(trace['direct_source']['review_ordinals'], [1])
            self.assertTrue(capture_matches(rows[1], 1234))
            self.assertFalse(capture_matches(rows[1], 1235))
            self.assertIsNone(rows[1]['dma_lock_us'])
            blocks = rows[1]['direct_check']['changed_blocks']
            self.assertEqual(blocks[0], dict(row_y=1080, block_byte_x=512, changed_bytes=64,
                                             first_byte_x=512, last_byte_x=575))
            self.assertEqual(blocks[1]['last_byte_x'], 5447)
        with self.assertRaises(ValueError):
            self.trace(0x330c, False, True)
        with self.assertRaises(ValueError):
            tear_blocks([0x400001])

    def test_direct_review_without_probe(self):
        for queue in (True, False):
            trace, rows = self.trace(0x330c, True, queue, probe=False)
            self.assertEqual(trace['direct_source']['review_ordinals'], [1])
            self.assertNotIn('changed_blocks', rows[1]['direct_check'])
            self.assertTrue(capture_matches(rows[1], 1234))
            trace, rows = self.trace(0x330d, True, queue, probe=False)
            self.assertEqual(trace['direct_source']['unexpected_callbacks'], [1])
            self.assertNotIn('direct_check', rows[1])
            self.assertFalse(capture_matches(rows[1], 1234))

    def test_callback_diagnostics(self):
        for queue in (True, False):
            trace, rows = self.trace(0x3307, True, queue)
            row = rows[1]
            self.assertFalse(capture_matches(row, 1234))
            self.assertIsNone(row['dma_return_to_nef_submit_us'])
            self.assertEqual(row['event_to_submit_us'], 2)
            self.assertEqual(row['event_to_callback_us'], 3)
            check = trace['direct_source']['source_changes'][0]['check']
            self.assertEqual(check['changed_rows_pct'], [50])
            self.assertEqual(check['notifications_to_check'], 1)
            self.assertEqual(check['frontend_at_check']['index'], 3)
            self.assertEqual(check['callback_to_check_us'], 1)

    def test_legacy_marker_needs_successful_matching_write(self):
        for queue in (True, False):
            _, rows = self.trace(0x3305, False, queue)
            row = rows[1]
            self.assertNotIn('direct_check', row)
            self.assertTrue(capture_matches(row, 1234))
            self.assertFalse(capture_matches(row, 1235))
            self.assertFalse(capture_matches(dict(row, write_result=1), 1234))
            self.assertFalse(capture_matches(dict(row, direct_source=False), 1234))
