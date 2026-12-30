#!/usr/bin/env python3
"""Run the startup probe through a simulated direct write with two synchronous submits."""
import json
import struct
import sys
from pathlib import Path

from unicorn import UC_HOOK_MEM_WRITE
from unicorn.arm_const import (UC_ARM_REG_LR, UC_ARM_REG_PC, UC_ARM_REG_R0, UC_ARM_REG_R1,
                               UC_ARM_REG_R2, UC_ARM_REG_R3)
from test_class_pool_unicorn import Harness, HEAP_BASE, MODULE_BASE, TICK_PAGE

CLEAN = 0x1034bdac
WRITE = 0x104739c8
FILE_SERVICE = 0x105c17e4
CONTROL = 0x20012618
VIDEO = 0x01000002
SUBMIT = 0x10518470
OTHER_RETURN = 0x10516a34
DATA_RETURN = 0x1051676a
ACTIVE = 0xc18117a8
TICK = TICK_PAGE + 8


class WriteHarness(Harness):
    def __init__(self, path):
        super().__init__(path)
        symbols = json.loads(Path(str(path) + '.json').read_text())['symbols']
        self.sym.update({k: MODULE_BASE + v for k, v in symbols.items()})
        for page in (0x10473000, 0x10516000, 0x10518000, 0x105c1000,
                     0xc1811000, 0x20012000, 0x20015000):
            self.uc.mem_map(page, 4096)
        self.write32(ACTIVE, 1)
        self.write32(TICK, 0xffff0000)
        self.write32(self.sym['rv_mxic_win'] + 18 * 4, 1)  # probe_done
        self.write32(self.sym['rv_mxic_orig_submit'], SUBMIT | 1)
        self.write32(self.sym['rv_write_trace_stage'], 3)
        if 'rv_write_trace_ordinal' in self.sym:
            self.write32(self.sym['rv_write_trace_ordinal'], 1)
        self.changes = []
        self.uc.hook_add(UC_HOOK_MEM_WRITE, self.track_control, begin=CONTROL, end=CONTROL + 3)
        self.service = []
        self.count = 0

    def track_control(self, uc, access, address, size, value, user_data):
        self.changes.append(value)

    def set_video(self):
        self.write32(CONTROL, VIDEO)
        self.write32(0x20012490, 0x00940002)
        self.write32(0x200124a0, 0x00940002)
        self.write32(0x20015010, 0xf8f8fc00)

    def submit(self, caller):
        self.uc.reg_write(UC_ARM_REG_R2, 0)
        self.uc.reg_write(UC_ARM_REG_R3, 0)
        self.uc.reg_write(UC_ARM_REG_LR, caller | 1)
        self.uc.reg_write(UC_ARM_REG_PC, self.sym['rv_mxic_submit_hook'])

    def _hook(self, uc, address, size, user_data):
        if address == CLEAN:
            uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))
        elif address == FILE_SERVICE:
            self.service.append((self.read32(self.sym['rv_mxic_active']), self.read32(CONTROL)))
            self.write32(uc.reg_read(UC_ARM_REG_R3), uc.reg_read(UC_ARM_REG_R2))
            uc.reg_write(UC_ARM_REG_R0, 0)
            uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))
        elif address == WRITE:
            self.resume = uc.reg_read(UC_ARM_REG_LR)
            self.write32(uc.reg_read(UC_ARM_REG_R3), uc.reg_read(UC_ARM_REG_R2))
            self.submit(OTHER_RETURN)
        elif address == SUBMIT:
            self.count += 1
            self.write32(TICK, self.read32(TICK) + (48000 if self.count % 2 else 96000))
            uc.reg_write(UC_ARM_REG_R0, 0)
            uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))
        elif address == OTHER_RETURN:
            self.submit(DATA_RETURN)
        elif address == DATA_RETURN:
            self.write32(ACTIVE, 0)
            uc.reg_write(UC_ARM_REG_R0, 0)
            uc.reg_write(UC_ARM_REG_PC, self.resume)
        else:
            super()._hook(uc, address, size, user_data)


class CheckpointHarness(WriteHarness):
    def __init__(self, path):
        super().__init__(path)
        for page in (0x104d6000, 0x24070000, 0x20380000, 0x20069000):
            self.uc.mem_map(page, 4096)
        self.files = []
        self.closed = []
        self.snapshot = None

    def _hook(self, uc, address, size, user_data):
        r0, r1 = uc.reg_read(UC_ARM_REG_R0), uc.reg_read(UC_ARM_REG_R1)
        result = 0
        if address == 0x104d67a4:
            self.files.append(bytes(uc.mem_read(r1, 14)).rstrip(bytes(1)))
        elif address == 0x104d67a8:
            result = 0x043a0080 if len(self.files) == 1 else 0
        elif address == 0x104d6834:
            pass
        elif address == 0x105c1896:
            result = 37
        elif address == FILE_SERVICE:
            self.snapshot = bytes(uc.mem_read(self.read32(r1 + 4), uc.reg_read(UC_ARM_REG_R2)))
            return super()._hook(uc, address, size, user_data)
        elif address == 0x105c1748:
            self.closed.append(r0)
        else:
            return super()._hook(uc, address, size, user_data)
        uc.reg_write(UC_ARM_REG_R0, result)
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))


class WarmupHarness(CheckpointHarness):
    def __init__(self, path, case):
        super().__init__(path)
        self.case = case
        self.pool_limits = [3 << 20 if case == 'memory' else 8 << 20, 0]
        self.created = []
        self.deleted = []
        self.header = None
        self.checked = False
        self.writes = []
        self.owner = self.pool_alloc_next + 32
        self.pool_alloc_next = self.owner
        self.uc.mem_write(self.owner, b'\xa5' * ((2 << 20) + 4095))
        self.write32(ACTIVE, int(case == 'active'))
        self.write32(self.sym['raw12_hook_worker_iterations'], 50)
        self.write32(self.sym['raw12_hook_frames'], 3)

    def _hook(self, uc, address, size, user_data):
        if MODULE_BASE <= address < self.image_end:
            return
        result = 0
        if address == 0x104d67a8:
            name = self.files[-1]
            result = 0x043a0084
            if name == br'A:\Z62APP.BIN':
                result = 0x043a0080 if self.case != 'missing' else 0x043a0084
            elif self.case == 'lookup':
                result = 0x043a0089
            elif self.case == 'full' or name == br'A:\Z62W000.BIN':
                result = 0x043a0080
            elif name in self.created and (not self.deleted or self.case == 'remains'):
                result = 0x043a0080
                self.write32(uc.reg_read(UC_ARM_REG_R0) + 24, 2101248 + int(self.case == 'size'))
        elif address == 0x104d6834:
            result = 0x043a0080 if not (self.checked and self.case == 'read_close') else 0x043a0089
        elif address == 0x104d6926:
            if self.closed != [37] or self.files[-1] != self.created[0] or self.deleted:
                raise AssertionError('incorrect verification order or file')
            dst = self.read32(uc.reg_read(UC_ARM_REG_R1) + 4)
            if uc.mem_read(dst, 512) != bytes(512):
                raise AssertionError('old marker still in buffer before verification')
            uc.mem_write(dst, bytes(512) if self.case == 'tag' else self.header[:512])
            self.write32(uc.reg_read(UC_ARM_REG_R3), 512 - int(self.case == 'read_short'))
            self.checked = True
            if self.case == 'late':
                self.write32(ACTIVE, 1)
            result = 0x043a0080 if self.case != 'read_error' else 0x043a0089
        elif address == 0x105c18ec:
            if not self.checked or self.read32(ACTIVE):
                raise AssertionError('delete before verification or during recording')
            self.deleted.append(bytes(uc.mem_read(uc.reg_read(UC_ARM_REG_R0), 14)))
            self.write32(TICK, self.read32(TICK) + 48000)
            result = 9 if self.case == 'delete_error' else 0
        elif address == 0x105c1896:
            self.created.append(bytes(uc.mem_read(uc.reg_read(UC_ARM_REG_R0), 14)))
            result = 0xffffffff if self.case == 'open' else 37
        elif address == WRITE:
            data, count = uc.reg_read(UC_ARM_REG_R1), uc.reg_read(UC_ARM_REG_R2)
            expected = bytes(count)
            if count == 4096:
                expected = struct.pack('<3I', 0x3157435a, 0xffff0000, 1) + bytes(count - 12)
                self.header = expected
            if data % 4096 or uc.mem_read(data, count) != expected or uc.reg_read(UC_ARM_REG_R0) != 37:
                raise AssertionError('invalid warmup data or handle')
            self.writes.append(count)
            self.write32(TICK, self.read32(TICK) + 48000 * len(self.writes))
            self.write32(uc.reg_read(UC_ARM_REG_R3), count - int(self.case == 'short'))
            if self.case == 'race':
                self.write32(ACTIVE, 1)
            if self.case == 'error' and len(self.writes) == 2:
                result = 7
        elif address == 0x105c1748:
            self.closed.append(uc.reg_read(UC_ARM_REG_R0))
            result = int(self.case == 'close')
        else:
            return super()._hook(uc, address, size, user_data)
        uc.reg_write(UC_ARM_REG_R0, result)
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))


def check_warmup(path):
    cleanup = dict(ok=1, late=2, tag=3, size=3, read_error=3, read_short=3, read_close=3,
                   delete_error=4, remains=5)
    cases = dict(active=2, race=2, sd=3, mov=3, missing=4, full=5, memory=6, open=7, short=8,
                 error=9, close=10, lookup=11)
    cases.update(dict.fromkeys(cleanup, 1))
    for case, status in cases.items():
        h = WarmupHarness(path, case)
        step = 'rv_cfb_warmup_step'
        if case == 'ok':
            h.write32(h.sym['raw12_hook_frames'], 2)
            h.call(step, [0, 1])
            if h.files or h.read32(h.sym['rv_warm']):
                raise AssertionError('did not wait for preview')
            h.write32(h.sym['raw12_hook_frames'], 3)
        h.call(step, [2 if case == 'sd' else int(case != 'ok'), int(case != 'mov')])
        h.write32(ACTIVE, 0)
        h.call(step, [1, 1])
        row = struct.unpack('<10I', h.uc.mem_read(h.sym['rv_warm'], 40))
        if row[0] != status or (case == 'ok' and row != (1, 1, 192000, 48000, 96000, 0, 0, 2097152, 0, 0)):
            raise AssertionError((case, row))
        if h.files and h.files[0] != br'A:\Z62APP.BIN':
            raise AssertionError(h.files)
        if case in ('sd', 'mov', 'active') and h.files:
            raise AssertionError((case, h.files))
        attempted = case in ('ok', 'delete_error', 'remains')
        meta = struct.unpack('<4I', h.uc.mem_read(h.sym['rv_warm'] + 40, 16))
        if meta != (0x31444352, cleanup.get(case, 0), 9 if case == 'delete_error' else 0, 48000 * attempted):
            raise AssertionError((case, meta))
        if h.deleted != (h.created if attempted else []):
            raise AssertionError((case, h.deleted))
        opened = case in cleanup or case in ('race', 'short', 'error', 'close')
        allocated = opened or case == 'open'
        if h.created != ([br'A:\Z62W001.BIN'] if allocated else []) or h.closed != ([37] if opened else []):
            raise AssertionError((case, h.created, h.closed))
        if h.writes != ([4096] * opened + [2 << 20] * (case in cleanup or case in ('error', 'close'))):
            raise AssertionError((case, h.writes))
        if h.pool_calls.count(('release', h.owner)) != int(allocated):
            raise AssertionError((case, h.pool_calls))
        if h.changes or h.service or h.read32(h.sym['rv_card_write_calls']) or h.read32(h.sym['rv_file_offset']):
            raise AssertionError('warmup affected MXIC, service or ZRV counters')
    print(f'{path}: CFB standby warmup passed')


def check_checkpoint(path):
    h = CheckpointHarness(path)
    h.set_video()
    if h.class45_probe:
        h.add_sim_class(45, 0xbb97d000, 33_177_600, 16_588_800, mode=0, units=2)
        if h.call('rv_uhd_allocate_dynamic', [64]) != 2:
            raise AssertionError('Class 45 allocation failed before checkpoint')
    h.write32(h.sym['rv_active_slots'], 2)
    h.write32(h.sym['rv_capacity'], 10_000_000)
    h.write32(h.sym['rv_file_offset'], 4096)
    h.call('rv_start_diag_write', [0])
    if h.files != [br'B:\RVS000.BIN', br'B:\RVS001.BIN'] or h.closed != [37]:
        raise AssertionError((h.files, h.closed))
    header = struct.unpack('<57I', h.snapshot)
    if header[:3] != (0x31535652, 2, 0) or header[12] != 2 or header[14] != 10_000_000:
        raise AssertionError('wrong checkpoint contents')
    if h.class45_probe:
        from analyze_zrv_source import read_allocations
        allocations = read_allocations(h.snapshot, 64)
        if [(a['backend'], a['pool']) for a in allocations] != [('class', 45)] * 2:
            raise AssertionError('Expected two Class 45 allocations in the SD snapshot')
    if h.changes or h.read32(h.sym['rv_file_offset']) != 4096 or h.read32(h.sym['rv_card_write_calls']):
        raise AssertionError('checkpoint disturbed ZRV counters or MXIC')
    print(f'{path}: startup checkpoint passed')


def check_sd(path):
    # A cached discovery or a missing CFB controller must never arm an SD write.
    for original in (0, SUBMIT | 1):
        h = WriteHarness(path)
        h.write32(h.sym['raw12_export_direct_enabled'], 0)
        h.write32(h.sym['rv_mxic_orig_submit'], original)
        h.set_video()
        for active in (1, 0):
            h.write32(ACTIVE, active)
            status = h.call('raw12_export_write', [1, HEAP_BASE, 4096])
            if status or h.read32(CONTROL) != VIDEO:
                raise AssertionError('SD write failed or changed video control')
        if h.service != [(0, VIDEO)] * 2 or h.count or h.changes:
            raise AssertionError(f'SD activated NVMe window: {h.service}')
    print(f'{path}: SD isolation passed')


def check_writes(path):
    check_sd(path)
    h = WriteHarness(path)
    if 'rv_cfb_warmup_step' in h.sym:
        check_warmup(path)
    if h.two_slot_probe:
        check_checkpoint(path)
    h.set_video()
    status = h.call('raw12_export_write', [1, HEAP_BASE, 4096])
    if status or h.count != 2 or h.changes != [0, VIDEO] or h.service:
        raise AssertionError('CFB submit window missing or not restored')
    print(f'{path}: CFB window passed')
    if 'rv_start_writes' not in h.sym:
        return
    h = WriteHarness(path)
    base = h.sym['rv_start_writes']
    for i in range(13):
        status = h.call('raw12_export_write', [1, HEAP_BASE, 4096])
        if status or h.read32(h.sym['rv_start_chunk']):
            raise AssertionError('write failed or probe pointer leaked')
        if i == 11:
            snapshot = h.uc.mem_read(base, 12 * 64)
    if h.count != 26 or h.uc.mem_read(base, 12 * 64) != snapshot:
        raise AssertionError('incorrect submit count or startup trace overwritten')
    for i, row in enumerate(struct.iter_unpack('<16I', snapshot)):
        expected = (3, 1, 4096 * i, 4096, (0xffff0000 + 144000 * i) & 0xffffffff,
                    144000, 1, 96000, 96000, 1, 48000, 48000, OTHER_RETURN, 0, int(i == 0), 0)
        if row != expected:
            raise AssertionError((i, row, expected))
    print(f'{path}: startup probe passed')


if __name__ == '__main__':
    if len(sys.argv) < 2:
        sys.exit('Pass a startup probe Z62APP.BIN path')
    for module in sys.argv[1:]:
        check_writes(Path(module))
