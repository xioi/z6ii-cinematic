#!/usr/bin/env python3
"""Exercise the RAW video class-pool allocator helpers in Unicorn."""
import argparse
import struct
import sys
from pathlib import Path

from unicorn import UC_ARCH_ARM, UC_HOOK_CODE, UC_MODE_THUMB, Uc
from unicorn.arm_const import (UC_ARM_REG_CPSR, UC_ARM_REG_LR, UC_ARM_REG_PC,
                               UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2,
                               UC_ARM_REG_R3, UC_ARM_REG_SP)

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
from qemu_module_image import convert  # noqa: E402

MODULE_BASE = 0xd1000000
CLASS_TABLE_BASE = 0xc1d6b6ac
CLASS_STRIDE = 0x2f70
CLASS_TABLE_SIZE = 0x130000
CLASS_COUNT = 83
UHD_PAYLOAD_BYTES = 10_000_000
HEAP_BASE = 0xc3000000
HEAP_SIZE = 0x01000000
STACK_TOP = HEAP_BASE + HEAP_SIZE - 0x1000
SENTINEL = 0x10298f00

STUB_QUERY = 0x10299f75 & ~1
STUB_ALLOC = 0x10299e4b & ~1
STUB_FREE = 0x10299ec1 & ~1
STUB_POOL_FREE = 0x1034c2b7 & ~1
STUB_POOL_LARGEST = 0x1034c2d9 & ~1
STUB_POOL_ALLOC = 0x1034c1f1 & ~1
STUB_POOL_RELEASE = 0x1034c23f & ~1
STUB_INVALIDATE = 0x1034bde9 & ~1
TICK_PAGE = 0x04266000

SYMBOLS = ('rv_class_try_allocate', 'rv_allocate_slot', 'rv_free_slot_buffer',
           'rv_alloc_log', 'rv_alloc_count', 'rv_frame_bytes', 'rv_preview_slots',
           'rv_class_tokens', 'rv_large_allocate_slots', 'rv_large_release',
           'rv_arena_count', 'rv_arena_tokens', 'rv_slot_carved', 'rv_input', 'rv_output')
OPTIONAL_SYMBOLS = ('rv_pcm_start', 'rv_pcm_owner', 'rv_tear_scan', 'rv_source_hash_parts', 'raw12_hook_frames', 'rv_uhd_allocate_dynamic', 'rv_capacity', 'rv_fill_job',
                    'rv_callback', 'rv_source_hash', 'rv_direct_source', 'rv_direct_hash',
                    'rv_state', 'rv_desc', 'rv_length', 'rv_crop_x', 'rv_crop_y', 'rv_height',
                    'raw12_single_pitch', 'rv_start_tick', 'rv_slot_ready_wait',
                    'rv_slot_trace', 'rv_dropped', 'rv_sample_fail')


class Harness:
    def __init__(self, module_path):
        manifest = Path(str(module_path) + '.json')
        import json
        metadata = json.loads(manifest.read_text())
        symbols = metadata['symbols']
        if 'rv_alloc_log' not in symbols:
            raise ValueError('Allocation tests require a module built with --raw12-video-source-trace')
        config = metadata.get('configuration', {})
        # Older 10 MB binaries used the payload size in the allocator's name.
        if 'rv_uhd_allocate_10mb' in symbols:
            symbols.setdefault('rv_uhd_allocate_dynamic', symbols['rv_uhd_allocate_10mb'])
        self.payload_bytes = UHD_PAYLOAD_BYTES
        if config.get('raw12_video_uhd_9mb_probe'):
            self.payload_bytes = 9_000_000
            check('rv_uhd_allocate_dynamic' in symbols and 'rv_start_writes' in symbols,
                  '9 MB probe missing dynamic allocation or startup trace')
            check(not any('warm' in name for name in symbols), 'unexpected warmup in 9 MB probe')
        self.two_slot_probe = config.get('raw12_video_uhd_two_slot_probe', False)
        self.class45_probe = config.get('raw12_video_uhd_class45_probe', False)
        self.image_end = MODULE_BASE + metadata['image_bytes']
        self.sym = {name: MODULE_BASE + symbols[name] for name in SYMBOLS}
        for name in OPTIONAL_SYMBOLS:
            if name in symbols:
                self.sym[name] = MODULE_BASE + symbols[name]
        data = Path(module_path).read_bytes()
        image, _ = convert(data, MODULE_BASE)
        self.uc = Uc(UC_ARCH_ARM, UC_MODE_THUMB)
        # The combined UHD, OpenGate and localized menu build exceeds 1 MiB with BSS.
        mapped_bytes = (len(image) + 0xfff) & ~0xfff
        self.uc.mem_map(MODULE_BASE - 0x1000, 0x1000 + mapped_bytes)
        self.uc.mem_write(MODULE_BASE, image)
        self.uc.mem_map(CLASS_TABLE_BASE & ~0xfff, CLASS_TABLE_SIZE)
        self.uc.mem_map(HEAP_BASE, HEAP_SIZE)
        self.uc.mem_map(TICK_PAGE, 0x1000)
        for address in (SENTINEL, STUB_QUERY, STUB_ALLOC, STUB_FREE, STUB_POOL_FREE,
                        STUB_POOL_LARGEST, STUB_POOL_ALLOC, STUB_POOL_RELEASE, STUB_INVALIDATE):
            page = address & ~0xfff
            try:
                self.uc.mem_map(page, 0x1000)
            except Exception:
                pass
        self.classes = {}
        self.class_queries = []
        self.class_allocs = []
        self.class_frees = []
        self.pool_calls = []
        self.heap_next = HEAP_BASE + 0x100000
        self.handle_next = HEAP_BASE + 0x800000
        self.pool_alloc_next = HEAP_BASE + 0x400000
        self.generic_free = {}
        self.generic_available = True
        self.pool_limits = None
        self.uc.hook_add(UC_HOOK_CODE, self._hook)
        for index in range(CLASS_COUNT):
            table = CLASS_TABLE_BASE + index * CLASS_STRIDE
            self.write32(table + 0x2f6c, 1)

    def write32(self, address, value):
        self.uc.mem_write(address, struct.pack('<I', value & 0xffffffff))

    def read32(self, address):
        return struct.unpack('<I', self.uc.mem_read(address, 4))[0]

    def add_class(self, cls, base, size, block, enabled=True, mode=1, available=8):
        table = CLASS_TABLE_BASE + cls * CLASS_STRIDE
        self.write32(table, base)
        self.write32(table + 4, size)
        self.write32(table + 8, block)
        self.uc.mem_write(table + 0x0d, bytes([mode]))
        self.write32(table + 0x2f6c, 0 if enabled else 1)
        self.classes[cls] = dict(base=base, size=size, block=block, available=available,
                                 mode=mode, enabled=enabled)

    def add_sim_class(self, cls, base, size, block, mode, units):
        table = CLASS_TABLE_BASE + cls * CLASS_STRIDE
        self.write32(table, base)
        self.write32(table + 4, size)
        self.write32(table + 8, block)
        self.uc.mem_write(table + 0x0d, bytes([mode]))
        self.write32(table + 0x2f6c, 0)
        info = dict(base=base, size=size, block=block, available=units, mode=mode,
                    enabled=True, simulate=True, used=0, chunks=units, free_blocks=units)
        self.classes[cls] = info
        return info

    def register_handle(self, cls, raw, allocated):
        h = self.handle_next
        q = h + 0x20
        self.handle_next += 0x40
        self.write32(h + 4, q)
        self.write32(q, raw)
        self.write32(q + 4, allocated)
        self.write32(q + 8, h)
        return h, q

    def _hook(self, uc, address, size, user_data):
        address &= ~1
        if address == SENTINEL:
            uc.emu_stop()
            return
        if address == STUB_QUERY:
            cls, size = uc.reg_read(UC_ARM_REG_R0), uc.reg_read(UC_ARM_REG_R1)
            self.class_queries.append((cls, size))
            info = self.classes.get(cls)
            if info and info['enabled'] and info.get('simulate'):
                result = info['chunks'] if info['mode'] == 0 else info['free_blocks']
            else:
                result = info['available'] if info and info['enabled'] else 0
            uc.reg_write(UC_ARM_REG_R0, result)
            uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))
            return
        if address == STUB_ALLOC:
            token, cls, size = (uc.reg_read(UC_ARM_REG_R0), uc.reg_read(UC_ARM_REG_R1),
                                uc.reg_read(UC_ARM_REG_R2))
            self.class_allocs.append((token, cls, size))
            info = self.classes.get(cls)
            if info and info['enabled'] and info.get('simulate'):
                result = 0
                if info['mode'] == 0:
                    if info['chunks'] > 0:
                        info['chunks'] -= 1
                        raw = info['base'] + info['used'] * info['block']
                        info['used'] += 1
                        allocated = info['block']
                        h, _ = self.register_handle(cls, raw, allocated)
                        self.write32(h, token)
                        result = h
                else:
                    need = (size + info['block'] - 1) // info['block']
                    if need <= info['free_blocks']:
                        raw = info['base'] + info['used'] * info['block']
                        info['used'] += need
                        info['free_blocks'] -= need
                        allocated = need * info['block']
                        h, _ = self.register_handle(cls, raw, allocated)
                        self.write32(h, token)
                        result = h
            else:
                behavior = self.alloc_behavior(cls)
                if behavior is None:
                    result = 0
                else:
                    raw, allocated, good_metadata = behavior
                    h, q = self.register_handle(cls, raw, allocated)
                    if not good_metadata:
                        self.write32(q + 8, 0)
                    else:
                        self.write32(h, token)
                    result = h
            uc.reg_write(UC_ARM_REG_R0, result)
            uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))
            return
        if address == STUB_FREE:
            handle, cls = uc.reg_read(UC_ARM_REG_R0), uc.reg_read(UC_ARM_REG_R1)
            self.class_frees.append((handle, cls))
            uc.reg_write(UC_ARM_REG_R0, 0)
            uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))
            return
        if address == STUB_INVALIDATE:
            uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))
            return
        if address in (STUB_POOL_FREE, STUB_POOL_LARGEST):
            pool = uc.reg_read(UC_ARM_REG_R0)
            largest = address == STUB_POOL_LARGEST
            self.pool_calls.append(('largest' if largest else 'free', pool))
            available = 0x200000 if largest else 0x400000
            if self.pool_limits is not None:
                available = self.pool_limits[pool]
            uc.reg_write(UC_ARM_REG_R0, available if self.generic_available else 0)
            uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))
            return
        if address == STUB_POOL_ALLOC:
            size, pool = uc.reg_read(UC_ARM_REG_R0), uc.reg_read(UC_ARM_REG_R1)
            self.pool_calls.append(('alloc', pool, size))
            pointer = self.pool_alloc_next
            available = self.generic_available
            if self.pool_limits is not None:
                available = available and size <= self.pool_limits[pool]
                if available:
                    self.pool_limits[pool] -= size
            if available:
                self.pool_alloc_next += (size + 0xfff) & ~0xfff
                self.generic_free[pointer] = True
            else:
                pointer = 0
            uc.reg_write(UC_ARM_REG_R0, pointer)
            uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))
            return
        if address == STUB_POOL_RELEASE:
            pointer = uc.reg_read(UC_ARM_REG_R0)
            self.pool_calls.append(('release', pointer))
            uc.reg_write(UC_ARM_REG_R0, 0)
            uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))
            return
        if MODULE_BASE <= address < self.image_end:
            return
        raise RuntimeError(f'unexpected external call at {address:#x}')

    def alloc_behavior(self, cls):
        if cls not in self.classes or not self.classes[cls]['enabled']:
            return None
        info = self.classes[cls]
        if 'raw' in info:
            if isinstance(info['raw'], tuple):
                return info['raw']
            return info['raw'], info['allocated'], info.get('good_metadata', True)
        raw = info['base'] + 0x1000
        allocated = max(info['block'], 0x20000)
        return raw, allocated, True

    def call(self, name, args, timeout=5_000_000):
        address = self.sym[name]
        uc = self.uc
        sp = (STACK_TOP - 0x1000) & ~7
        for index, value in enumerate(args[4:]):
            self.write32(sp + index * 4, value)
        uc.reg_write(UC_ARM_REG_SP, sp)
        uc.reg_write(UC_ARM_REG_LR, SENTINEL | 1)
        for index, value in enumerate(args[:4]):
            uc.reg_write((UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3)[index],
                         value & 0xffffffff)
        uc.emu_start(address | 1, 0, timeout=timeout)
        return uc.reg_read(UC_ARM_REG_R0)

    def alloc_args(self, stage=2, bytes_=1087, align=64, need=1024, token=0):
        buffer = STACK_TOP - 0x800
        allocation = buffer
        class_id = buffer + 4
        handle = buffer + 8
        for address in (allocation, class_id, handle):
            self.write32(address, 0)
        args = [stage, bytes_, align, need, token, allocation, class_id, handle]
        return args, allocation, class_id, handle

    def reset_log(self):
        self.write32(self.sym['rv_alloc_count'], 0)

    def log_entries(self):
        count = self.read32(self.sym['rv_alloc_count'])
        log = self.sym['rv_alloc_log']
        return [struct.unpack('<4I', self.uc.mem_read(log + 16 * i, 16)) for i in range(count)]


def check(condition, message):
    if not condition:
        raise AssertionError(message)


def uhd_harness(module_path, pool1):
    h = Harness(module_path)
    h.pool_limits = [15525488, pool1]
    h.pool_alloc_next = 0xa0000000  # synthetic, outside the class ranges
    h.write32(h.sym['rv_frame_bytes'], 13789536)
    for i in range(4):
        h.write32(h.sym['rv_preview_slots'] + i * 4, 0x82c00000 + i * 25746432)
    h.add_sim_class(82, 0x82500000, 4 * 25746432, 25746432, mode=0, units=4)
    h.add_sim_class(45, 0xbb97d000, 33177600, 16588800, mode=0, units=2)
    h.add_sim_class(15, 0xdda4c800, 5 * 3459072, 3459072, mode=1, units=5)
    return h


def check_class45_probe(module_path):
    request = ((UHD_PAYLOAD_BYTES + 64 + 4095) & ~4095) + 4095
    base, block = 0xbb97d000, 16_588_800
    # Other classes and both generic pools are available in all cases.
    # An unusually large single lease must not substitute for two handles.
    for units, size, overlap, expected in ((2, block, False, 2), (1, block, False, 0),
                                            (0, block, False, 0), (1, block * 2, False, 0),
                                            (2, block, True, 0)):
        h = uhd_harness(module_path, 22_183_808)
        h.add_sim_class(45, base, 2 * block, size, mode=0, units=units)
        if overlap:
            h.write32(h.sym['rv_preview_slots'], base + block)
        count = h.call('rv_uhd_allocate_dynamic', [64])
        check(count == expected, 'Class 45 isolation or rollback failed')
        check(h.read32(h.sym['rv_arena_count']) == count, 'partial Class 45 lease retained')
        check(not h.pool_calls and h.class_queries == [(45, request)] * (2 if units else 1),
              'Class 45 probe queried another pool')
        check(len(h.class_allocs) == units and len({a[0] for a in h.class_allocs}) == units,
              'expected separate Class 45 tokens')
        if count:
            outputs = [h.read32(h.sym['rv_output'] + i * 4) for i in range(2)]
            check(outputs == [base + 64, base + block + 64], 'wrong Class 45 outputs')
            check(all(h.read32(h.sym['rv_input'] + i * 4) == 0 for i in range(2)),
                  'unexpected private input')
            check([entry[:2] for entry in h.log_entries()] == [(23 | (0x80 | 45) << 8, request)] * 2,
                  'wrong allocation trace')
            h.uc.mem_map(h.pool_alloc_next, 0x120000)
            h.call('rv_pcm_start', [])
            check(h.read32(h.sym['rv_pcm_owner']) != 0, 'Class 45 PCM startup failed')
            h.call('rv_large_release', [])
        else:
            check(not any(h.read32(h.sym['rv_slot_carved'] + i * 4) for i in range(2)),
                  'partial slot marked active')
        check(len(h.class_frees) == units and len(set(h.class_frees)) == units and
              all(cls == 45 for _, cls in h.class_frees), 'incorrect Class 45 release')


def check_two_slot_probe(module_path):
    request = ((UHD_PAYLOAD_BYTES + 64 + 4095) & ~4095) + 4095
    pcm_bytes = 4 * 48000 * 5 + 208896 + 4095
    threshold = request + pcm_bytes + (2 << 20) + 4096
    for pool0, pool1, count in ((14_978_120, 22_196_104, 2), (4 * request, threshold, 2),
                                (14_978_120, threshold - 1, 0), (request, 4 * request, 0)):
        h = uhd_harness(module_path, pool1)
        h.pool_limits[0] = pool0
        check(h.call('rv_uhd_allocate_dynamic', [64]) == count, 'unexpected probe slot count')
        check(not h.class_queries and not h.class_allocs, 'probe accessed a class pool')
        allocations = [call for call in h.pool_calls if call[0] == 'alloc']
        check(h.read32(h.sym['rv_arena_count']) == count, 'partial allocation retained')
        if count:
            check(allocations == [('alloc', 0, request), ('alloc', 1, request)], 'wrong pool')
            slots = [h.read32(h.sym['rv_output'] + i * 4) for i in range(count)]
            check(all(p % 4096 == 64 for p in slots) and slots[1] - slots[0] >= request,
                  'misaligned or overlapping probe output')
            h.uc.mem_map(h.pool_alloc_next, (pcm_bytes + 4095) & ~4095)
            h.call('rv_pcm_start', [])
            check(h.read32(h.sym['rv_pcm_owner']) != 0, 'no room for PCM')
            h.call('rv_large_release', [])
        check(sum(c[0] == 'release' for c in h.pool_calls) == len(allocations), 'leaked probe slot')


def check_uhd_dynamic(module_path, payload_bytes):
    size = (payload_bytes + 64 + 4095) & ~4095
    request = size + 4095
    pcm_bytes = 4 * 48000 * 5 + 208896 + 4095
    reserve = pcm_bytes + (2 << 20) + 4096
    # V028: two 10 MB requests fit pool 1, but the second starved PCM.
    blocks = (request + 65535) // 65536
    no_class74 = 6 if payload_bytes == 9_000_000 else 5
    v028_slots = no_class74 + 1
    for pool1, blocks74, expected in ((0, 0, 4), (22_183_808, 0, no_class74),
                                      (22_183_808, blocks - 1, no_class74),
                                      (22_196_104, 153, v028_slots),
                                      (2 * request + reserve - 1, 153, 6),
                                      (2 * request + reserve, 153, 7),
                                      (4 * request + reserve, 0, 8)):
        h = uhd_harness(module_path, pool1)
        if blocks74:
            h.pool_limits[0] = 14_978_120
            h.add_sim_class(74, 0xd3ccb400, 12_582_912, 65_536, mode=1, units=blocks74)
        check(h.call('rv_uhd_allocate_dynamic', [64]) == expected, f'wrong slot count for {payload_bytes} bytes')
        outputs = sorted(h.read32(h.sym['rv_output'] + i * 4) for i in range(expected))
        check(all(ptr and ptr % 4096 == 64 for ptr in outputs), 'misaligned output')
        check(all(b - a >= size for a, b in zip(outputs, outputs[1:])), 'overlapping slots')
        check(all(h.read32(h.sym['rv_input'] + i * 4) == 0 for i in range(expected)),
              'dynamic UHD allocated private inputs')
        check(all(call[2] == request for call in h.pool_calls if call[0] == 'alloc'),
              'unexpected generic request')
        h.write32(h.sym['rv_capacity'], payload_bytes)
        h.call('rv_fill_job', [0, 0x82c00000])
        check(h.read32(h.sym['rv_desc'] + 8 * 4) == payload_bytes, 'wrong NEF limit')
        check(h.read32(h.sym['rv_desc'] + 18 * 4) == h.read32(h.sym['rv_output']),
              'wrong NEF destination')
        h.call('rv_large_release', [])
        used74 = int(blocks74 >= blocks)
        check(sum(cls == 74 for _, cls in h.class_frees) == used74, 'wrong class-74 release count')
        check(sum(c[0] == 'release' for c in h.pool_calls) == expected - 3 - used74,
              'generic output leak')
    # Replay the actual audio allocation on the V028 pool budget. Fake
    # class and slot addresses are never written. Map only the PCM area.
    h = uhd_harness(module_path, 22_196_104)
    h.pool_limits[0] = 14_978_120
    h.add_sim_class(74, 0xd3ccb400, 12_582_912, 65_536, mode=1, units=153)
    check(h.call('rv_uhd_allocate_dynamic', [64]) == v028_slots, 'V028 slot count')
    h.uc.mem_map(h.pool_alloc_next, (pcm_bytes + 4095) & ~4095)
    h.call('rv_pcm_start', [])
    check(h.read32(h.sym['rv_pcm_owner']) != 0, 'V028 PCM allocation failed')
    check(h.pool_limits[1] >= 2 << 20, 'PCM allocation consumed pool reserve')
    h = Harness(module_path)
    h.generic_available = False
    h.add_sim_class(45, 0xbb97d000, 16588800, 16588800, mode=0, units=1)
    check(h.call('rv_uhd_allocate_dynamic', [64]) == 0, 'single slot accepted')
    check(len(h.class_frees) == 1 and not h.read32(h.sym['rv_arena_count']), 'partial leak')


def check_uhd_capacity(module_path):
    # Independent startup attempts. P4K v3 and V018/V020 were separate
    # recordings. Model optimistic contiguous blocks, without heap overhead.
    output_size = (6064 * 2160 + 64 + 4095) & ~4095
    request = output_size + 4095
    # Final case is a positive control with a hypothetical larger pool 1.
    for slots, expected, pool1 in ((5, 5, 22183808), (6, 0, 22183808),
                                   (8, 0, 22183808), (8, 8, 4 * request)):
        h = uhd_harness(module_path, pool1)
        result = h.call('rv_large_allocate_slots', [slots, 0, output_size, 64, 4096])
        check(result == expected, f'UHD {slots} requested, got {result}')
        check(h.read32(h.sym['rv_arena_count']) == expected, 'unexpected live UHD leases')
        check([pool for op, pool, *_ in h.pool_calls if op == 'alloc'] ==
              [0] + [0, 1] * (slots - 4 if expected else 2), 'unexpected pool order')
        if expected:
            h.call('rv_large_release', [])
        check(sorted(cls for _, cls in h.class_frees) == [15, 45, 45, 82, 82, 82, 82],
              'missing class release or preview overlap rejection')
        check(sorted(ptr for op, ptr, *_ in h.pool_calls if op == 'release') ==
              [0xa0000000 + i * (output_size + 4096) for i in range((expected or 5) - 3)],
              'generic lease leak')


def run_tests(module_path):
    h = Harness(module_path)
    base = HEAP_BASE + 0x200000

    # Preferred class 15 succeeds; metadata and allocation log are correct.
    h.add_class(15, base, 0x1000000, 0x100000, available=7)
    h.reset_log()
    args, allocation, class_id, handle = h.alloc_args(bytes_=1087, token=3)
    result = h.call('rv_class_try_allocate', args)
    check(result == 1, f'class allocation failed: {result}')
    raw = h.read32(allocation)
    cls = h.read32(class_id)
    hd = h.read32(handle)
    check(raw == base + 0x1000, f'raw mismatch {raw:#x}')
    check(cls == 15, f'class mismatch {cls}')
    check(hd != 0, 'handle missing')
    check(h.read32(hd) == h.sym['rv_class_tokens'] + 3 * 4, 'token pointer not stored')
    entries = h.log_entries()
    check(len(entries) == 1, 'allocation log count mismatch')
    tag, requested, available, block = entries[0]
    check(tag == (2 | ((0x80 | 15) << 8)), f'tag mismatch {tag:#x}')
    check((requested, available, block) == (1087, 7, 0x100000), 'log payload mismatch')

    # Bad metadata (back-pointer mismatch) releases the lease and rejects.
    h.add_class(44, base + 0x1000000, 0x1000000, 0x100000, available=4)
    h.classes[15]['available'] = 0
    h.classes[44]['raw'] = (base + 0x1000000 + 0x1000, 0x20000, False)
    h.class_frees.clear()
    h.reset_log()
    args, allocation, class_id, handle = h.alloc_args()
    result = h.call('rv_class_try_allocate', args)
    check(result == 0, 'bad metadata accepted')
    check(h.read32(allocation) == 0, 'allocation written on failure')
    check(any(cls == 44 for _, cls in h.class_frees), 'bad metadata lease not released')
    check(not h.log_entries(), 'failed class attempt logged')

    # Too-small allocated block is rejected and released.
    h.classes[44]['raw'] = (base + 0x1000000 + 0x1000, 1024, True)
    h.class_frees.clear()
    args, allocation, class_id, handle = h.alloc_args(bytes_=1087)
    result = h.call('rv_class_try_allocate', args)
    check(result == 0, 'undersized allocation accepted')
    check(any(cls == 44 for _, cls in h.class_frees), 'undersized lease not released')

    # Overlap with a preview slot is rejected.
    raw = base + 0x1000000 + 0x1000
    h.classes[44]['raw'] = (raw, 0x20000, True)
    h.write32(h.sym['rv_frame_bytes'], 1024)
    h.write32(h.sym['rv_preview_slots'], raw + 512)
    h.class_frees.clear()
    args, allocation, class_id, handle = h.alloc_args()
    result = h.call('rv_class_try_allocate', args)
    check(result == 0, 'preview-overlapping allocation accepted')
    check(any(cls == 44 for _, cls in h.class_frees), 'overlapping lease not released')
    h.write32(h.sym['rv_preview_slots'], 0)

    # Preferred order: class 15 is chosen before class 44 when both work.
    h.classes[15]['available'] = 5
    h.classes[15]['raw'] = (base + 0x1000, 0x20000, True)
    h.classes[44]['raw'] = (raw, 0x20000, True)
    h.class_queries.clear()
    h.reset_log()
    args, allocation, class_id, handle = h.alloc_args()
    result = h.call('rv_class_try_allocate', args)
    check(result == 1 and h.read32(class_id) == 15, 'preferred order not used')
    check(h.class_queries and h.class_queries[0][0] == 15, 'unexpected query order')

    # Disabled class (non-zero invalid flag) is skipped without querying.
    h.add_class(15, base, 0x1000000, 0x100000, enabled=False, available=9)
    h.class_queries.clear()
    h.classes[44]['available'] = 3
    args, allocation, class_id, handle = h.alloc_args()
    result = h.call('rv_class_try_allocate', args)
    check(result == 1 and h.read32(class_id) == 44, 'disabled class used')
    check(all(cls != 15 for cls, _ in h.class_queries), 'disabled class queried')

    # Fallback to generic pool when all classes are unavailable.
    h.classes[15]['enabled'] = False
    h.classes[44]['enabled'] = False
    h.reset_log()
    calls_before = len(h.pool_calls)
    buffer = STACK_TOP - 0x800
    allocation, class_id, handle = buffer, buffer + 4, buffer + 8
    for address in (allocation, class_id, handle):
        h.write32(address, 0)
    args = [2, 1087, 64, 1024, 1, 0, 0, allocation, class_id, handle]
    h.call('rv_allocate_slot', args)
    check(h.read32(allocation) != 0, 'generic fallback did not allocate')
    check(h.read32(class_id) == 0 and h.read32(handle) == 0, 'fallback set class state')
    entries = h.log_entries()
    check(len(entries) == 1 and entries[0][0] == 2, 'generic log missing')
    check(any(call[0] == 'alloc' for call in h.pool_calls[calls_before:]), 'generic alloc not called')

    # free_slot_buffer dispatches class leases and generic allocations correctly.
    h.class_frees.clear()
    h.class_allocs.clear()
    h.add_class(15, base, 0x1000000, 0x100000, available=5)
    raw = base + 0x1000
    lease, _ = h.register_handle(15, raw, 0x20000)
    h.write32(allocation, raw)
    h.write32(class_id, 15)
    h.write32(handle, lease)
    h.pool_calls.clear()
    h.call('rv_free_slot_buffer', [allocation, class_id, handle])
    check(h.class_frees == [(lease, 15)], 'class fallback free not dispatched')
    check(h.read32(allocation) == 0 and h.read32(class_id) == 0 and h.read32(handle) == 0,
          'class slots not cleared')
    check(not any(call[0] == 'release' for call in h.pool_calls), 'generic free called for class lease')

    generic = HEAP_BASE + 0x300000
    h.write32(allocation, generic)
    h.write32(class_id, 0)
    h.write32(handle, 0)
    h.pool_calls.clear()
    h.call('rv_free_slot_buffer', [allocation, class_id, handle])
    check(('release', generic) in h.pool_calls, 'generic free not called')
    check(h.read32(allocation) == 0, 'generic allocation not cleared')

    # Class 80 is outside the old 0..63 scan and uses a distinct token address.
    for cls in range(CLASS_COUNT):
        h.add_class(cls, 0, 0, 0, enabled=False)
    arena_base = HEAP_BASE + 0x200000
    h.add_sim_class(80, arena_base, 3 * 8192, 8192, mode=0, units=3)
    h.class_allocs.clear()
    h.class_frees.clear()
    h.reset_log()
    result = h.call('rv_large_allocate_slots', [10, 1000, 1024, 64, 256])
    check(result == 10, f'class-80 large slot count mismatch: {result}')
    token_base = h.sym['rv_arena_tokens']
    check([token for token, _, _ in h.class_allocs] ==
          [token_base + i * 4 for i in range(3)], 'arena token addresses not passed')
    check(all(cls == 80 for _, cls, _ in h.class_allocs), 'class 80 not used')
    h.call('rv_large_release', [])
    check(len(h.class_frees) == 3, 'class-80 arena leases not released')

    # Large-slot arena carving: mode-0 chunks are split into 10 input/output pairs.
    for cls in range(CLASS_COUNT):
        h.add_class(cls, 0, 0, 0, enabled=False)
    h.add_sim_class(48, arena_base, 8192, 8192, mode=0, units=1)
    h.add_sim_class(55, arena_base + 0x10000, 6144, 6144, mode=0, units=1)
    h.add_sim_class(57, arena_base + 0x20000, 6144, 6144, mode=0, units=1)
    h.write32(h.sym['rv_frame_bytes'], 0)
    for i in range(4):
        h.write32(h.sym['rv_preview_slots'] + i * 4, 0)
    h.class_allocs.clear()
    h.class_frees.clear()
    h.reset_log()
    result = h.call('rv_large_allocate_slots', [10, 1000, 1024, 64, 256])
    check(result == 10, f'large slot count mismatch: {result}')
    check(h.read32(h.sym['rv_arena_count']) == 3, 'arena count mismatch')
    ranges = []
    for i in range(10):
        check(h.read32(h.sym['rv_slot_carved'] + i * 4) == 1, f'slot {i} not carved')
        inp = h.read32(h.sym['rv_input'] + i * 4)
        out = h.read32(h.sym['rv_output'] + i * 4)
        check(inp >= HEAP_BASE and inp < HEAP_BASE + HEAP_SIZE, f'input {i} out of range')
        check(out >= HEAP_BASE and out < HEAP_BASE + HEAP_SIZE, f'output {i} out of range')
        check((inp & 63) == 0, f'input {i} misaligned')
        check(((out - 64) & 255) == 0, f'output {i} base misaligned')
        ranges.append((inp, inp + 1000))
        ranges.append((out - 64, out - 64 + 1024))
    ranges.sort()
    for left, right in zip(ranges, ranges[1:]):
        check(left[1] <= right[0], 'carved buffers overlap')
    check(len(h.class_allocs) == 3, 'expected 3 arena allocations')
    check(len(h.log_entries()) == 3 and all(e[0] & 0xff == 23 for e in h.log_entries()),
          'arena allocation log missing')
    h.call('rv_large_release', [])
    check(h.read32(h.sym['rv_arena_count']) == 0, 'arena count not cleared')
    check(len(h.class_frees) == 3, 'arena leases not released')
    check(sorted(cls for _, cls in h.class_frees) == [48, 55, 57], 'wrong arena classes freed')

    # Mode-1 block pool: each 2-block request carves one slot pair, 10 times.
    for cls in range(CLASS_COUNT):
        h.add_class(cls, 0, 0, 0, enabled=False)
    h.add_sim_class(45, arena_base, 20 * 1024, 1024, mode=1, units=20)
    h.class_allocs.clear()
    h.class_frees.clear()
    h.reset_log()
    result = h.call('rv_large_allocate_slots', [10, 1000, 1024, 64, 256])
    check(result == 10, f'mode-1 large slot count mismatch: {result}')
    check(h.read32(h.sym['rv_arena_count']) == 10, 'mode-1 arena count mismatch')
    check(len(h.class_allocs) == 10 and all(cls == 45 for _, cls, _ in h.class_allocs),
          'mode-1 allocation count mismatch')
    h.call('rv_large_release', [])
    check(len(h.class_frees) == 10, 'mode-1 leases not released')

    # Four compact UHD pairs fit the four class-82 chunks returned by P4K v3.
    for cls in range(CLASS_COUNT):
        h.add_class(cls, 0, 0, 0, enabled=False)
    class82_base = 0x82500000
    class82_block = 25746432
    h.add_sim_class(82, class82_base, 4 * class82_block, class82_block, mode=0, units=4)
    h.class_allocs.clear()
    h.class_frees.clear()
    h.pool_calls.clear()
    h.reset_log()
    input_bytes = 12441600
    output_size = 12443648
    result = h.call('rv_large_allocate_slots', [4, input_bytes, output_size, 64, 4096])
    check(result == 4, f'class-82 compact slot count mismatch: {result}')
    check(h.read32(h.sym['rv_arena_count']) == 4, 'class-82 arena count mismatch')
    check(not any(call[0] == 'alloc' for call in h.pool_calls),
          'class-82 compact allocation used generic pool')
    for i in range(4):
        raw = class82_base + i * class82_block
        inp = h.read32(h.sym['rv_input'] + i * 4)
        out = h.read32(h.sym['rv_output'] + i * 4)
        check(inp == raw, f'class-82 input {i} address mismatch')
        check(out >= raw and out - 64 + output_size <= raw + class82_block,
              f'class-82 output {i} exceeds chunk')
    h.call('rv_large_release', [])
    check(len(h.class_frees) == 4 and all(cls == 82 for _, cls in h.class_frees),
          'class-82 compact leases not released')

    # Direct-source UHD allocates four outputs without private input buffers.
    for cls in range(CLASS_COUNT):
        h.add_class(cls, 0, 0, 0, enabled=False)
    h.add_sim_class(45, arena_base, 2 * 1600, 1600, mode=0, units=2)
    h.add_sim_class(15, arena_base + 0x10000, 1600, 1600, mode=0, units=1)
    h.class_allocs.clear()
    h.class_frees.clear()
    h.pool_calls.clear()
    h.reset_log()
    result = h.call('rv_large_allocate_slots', [4, 0, 1024, 64, 256])
    check(result == 4, f'direct-source output count mismatch: {result}')
    check(all(h.read32(h.sym['rv_input'] + i * 4) == 0 for i in range(4)),
          'direct-source allocated private inputs')
    check(h.read32(h.sym['rv_arena_count']) == 4, 'direct-source arena count mismatch')
    check(sum(call[0] == 'alloc' for call in h.pool_calls) == 1,
          'direct-source generic output missing')
    h.call('rv_large_release', [])
    check(len(h.class_frees) == 3 and
          sum(call[0] == 'release' for call in h.pool_calls) == 1,
          'direct-source outputs not released')

    # Two UHD slots use the observed class 45/15 chunks plus a generic arena.
    for cls in range(CLASS_COUNT):
        h.add_class(cls, 0, 0, 0, enabled=False)
    h.add_sim_class(45, arena_base, 2 * 1600, 1600, mode=0, units=2)
    h.add_sim_class(15, arena_base + 0x10000, 1600, 1600, mode=0, units=1)
    h.class_allocs.clear()
    h.class_frees.clear()
    h.pool_calls.clear()
    h.reset_log()
    result = h.call('rv_large_allocate_slots', [2, 1087, 1024, 64, 256])
    check(result == 2, f'two-slot arena count mismatch: {result}')
    check(h.read32(h.sym['rv_arena_count']) == 4, 'generic arena fallback not used')
    check(any(call[0] == 'alloc' for call in h.pool_calls), 'generic arena allocation missing')
    check(h.read32(h.sym['rv_slot_carved']) == 1 and
          h.read32(h.sym['rv_slot_carved'] + 4) == 1 and
          h.read32(h.sym['rv_slot_carved'] + 8) == 0, 'wrong two-slot carve mask')
    h.call('rv_large_release', [])
    check(sorted(cls for _, cls in h.class_frees) == [15, 45, 45],
          'two-slot class leases not released')
    check(sum(call[0] == 'release' for call in h.pool_calls) == 1,
          'generic arena lease not released')

    # Insufficient arena capacity fails cleanly and releases partial leases.
    for cls in range(CLASS_COUNT):
        h.add_class(cls, 0, 0, 0, enabled=False)
    h.add_sim_class(48, arena_base, 2048, 2048, mode=0, units=1)
    h.generic_available = False
    h.class_allocs.clear()
    h.class_frees.clear()
    h.reset_log()
    result = h.call('rv_large_allocate_slots', [10, 1000, 1024, 64, 256])
    check(result == 0, 'insufficient arena capacity accepted')
    check(h.read32(h.sym['rv_arena_count']) == 0, 'failed arena not released')
    check(len(h.class_frees) == 1, 'partial arena lease not released')
    check(all(h.read32(h.sym['rv_slot_carved'] + i * 4) == 0 for i in range(10)),
          'failed slots left carved')

    if 'rv_direct_source' in h.sym:
        check_uhd_capacity(module_path)
        if h.class45_probe:
            check(h.two_slot_probe, 'Class 45 probe missing two-slot diagnostics')
            check_class45_probe(module_path)
        elif h.two_slot_probe:
            check_two_slot_probe(module_path)
        elif 'rv_uhd_allocate_dynamic' in h.sym:
            check_uhd_dynamic(module_path, h.payload_bytes)
        capacity = h.payload_bytes if 'rv_uhd_allocate_dynamic' in h.sym else 6064 * 2160
        h.write32(h.sym['rv_capacity'], capacity)
        source = HEAP_BASE + 0x600000
        for i in range(2048):
            h.uc.mem_write(source + i, bytes([(i * 37 + 11) & 0xff]))
        h.write32(h.sym['rv_height'], 8)
        h.write32(h.sym['rv_crop_x'], 0)
        h.write32(h.sym['rv_crop_y'], 0)
        h.write32(h.sym['raw12_single_pitch'], 64)
        parts = HEAP_BASE + 0x610000
        if 'rv_source_hash_parts' in h.sym:
            expected_hash = h.call('rv_source_hash_parts', [source, parts])
            check(expected_hash == h.call('rv_source_hash_parts', [source, 0]),
                  'diagnostics changed the source hash')
        else:
            expected_hash = h.call('rv_source_hash', [source])
        success = 0x42192c02
        for length, code, state in ((0, success, 0), (capacity, success, 3),
                                    (capacity+1, success, 0), (12345, 0, 0)):
            h.write32(h.sym['rv_desc'] + 25 * 4, length)
            h.write32(h.sym['rv_direct_source'], source)
            h.write32(h.sym['rv_direct_hash'], expected_hash)
            h.write32(h.sym['rv_state'], 2)
            h.call('rv_callback', [code, 0])
            check(h.read32(h.sym['rv_state']) == state, 'direct callback validation')
        h.write32(h.sym['rv_desc'] + 25 * 4, 12345)
        h.write32(h.sym['rv_direct_source'], source)
        h.write32(h.sym['rv_direct_hash'], expected_hash)
        h.write32(h.sym['rv_state'], 2)
        h.call('rv_callback', [success, 0])
        check(h.read32(h.sym['rv_state']) == 3, 'unchanged direct source not READY')
        check(h.read32(h.sym['rv_length']) == 12345, 'direct callback length mismatch')
        h.write32(h.sym['rv_direct_source'], source)
        h.write32(h.sym['rv_direct_hash'], expected_hash)
        h.write32(h.sym['rv_state'], 2)
        if 'rv_source_hash_parts' in h.sym:
            import json
            config = json.loads(Path(str(module_path) + '.json').read_text())['configuration']
            words = 92 if config['raw12_video_queue_trace'] else 90
            trace = HEAP_BASE + 0x620000
            h.write32(h.sym['rv_slot_trace'], trace)
            h.write32(trace + (words - 7) * 4, 32)
            h.write32(h.sym['raw12_hook_frames'], 123)
            h.uc.mem_map(0x20068000, 0x2000)
            h.uc.mem_map(0xc1806000, 0x1000)
            h.write32(0x20069a74, 3)
        h.uc.mem_write(source + 2 * 64 + 256, b'\xff')
        dropped = h.read32(h.sym['rv_dropped'])
        h.call('rv_callback', [success, 0])
        check(h.read32(h.sym['rv_state']) == 3, 'changed direct source not READY')
        check(h.read32(h.sym['rv_dropped']) == dropped, 'unexpected source drop')
        check(h.read32(trace + 13 * 4) == 0x330c, 'missing direct review marker')
        if 'rv_source_hash_parts' in h.sym:
            check(h.read32(trace + 11 * 4) == 123 and h.read32(trace + 30 * 4) == 3,
                  'callback frontend snapshot missing')
            changed = [i for i in range(3) if h.read32(parts + i * 4) !=
                       h.read32(trace + (words - 13 + i) * 4)]
            check(changed == [0], f'wrong changed regions: {changed}')

        h.write32(h.sym['rv_slot_trace'], 0)
        h.write32(h.sym['rv_direct_source'], source)
        h.write32(h.sym['rv_direct_hash'], expected_hash)
        h.write32(h.sym['rv_state'], 2)
        h.call('rv_callback', [success, 0])
        check(h.read32(h.sym['rv_state']) == 3 and h.read32(h.sym['rv_dropped']) == dropped,
              'source change dropped without trace')
        h.write32(h.sym['rv_slot_trace'], trace)
        if 'rv_tear_scan' in h.sym:
            source = HEAP_BASE + 0x100000
            h.write32(h.sym['rv_height'], 2160)
            h.write32(h.sym['raw12_single_pitch'], 6064)
            h.write32(h.sym['rv_capacity'], capacity)
            h.write32(trace + (words - 7) * 4, 64)
            initial = h.call('rv_tear_scan', [0, source, parts, 0])
            check(initial == h.call('rv_source_hash_parts', [source, 0]), 'probe hash changed')
            # Mirror the first and last sampled rows and one extra column.
            for offset in (540*6064+256, 1620*6064+768, 1080*6064+2880):
                h.uc.mem_write(source + offset + 3, b'\x0a')
                h.uc.mem_write(source + offset + 51, b'\x0b')
            for code, length, state in ((0x42192c02, capacity, 3), (0, 12345, 0),
                                        (0x42192c02, 0, 0), (0x42192c02, capacity + 1, 0)):
                h.write32(h.sym['rv_direct_source'], source)
                h.write32(h.sym['rv_direct_hash'], initial)
                h.write32(h.sym['rv_desc'] + 25 * 4, length)
                h.write32(h.sym['rv_state'], 2)
                dropped = h.read32(h.sym['rv_dropped'])
                h.call('rv_callback', [code, 0])
                check(h.read32(h.sym['rv_state']) == state, 'wrong review callback state')
                check(h.read32(h.sym['rv_dropped']) == dropped + (state == 0), 'wrong drop count')
                if state == 3:
                    check(h.read32(trace + 13 * 4) == 0x330c, 'missing review marker')
                    diff = [h.read32(trace + (words - k) * 4) for k in (10,9,8,6,5,4,3,2,1)]
                    check(diff == [0x330302, 0, 0x330302, 0, 0x330302, 0, 0, 0, 0],
                          f'wrong changed bytes {diff}')

    print(f'class-pool Unicorn tests passed ({Path(module_path).name})')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('module', type=Path)
    args = parser.parse_args()
    run_tests(args.module)


if __name__ == '__main__':
    main()
