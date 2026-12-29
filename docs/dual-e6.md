**中文** | [English](#english) | [返回首页](../README.md)

# 双 EXPEED 6（副核）开发指南

适用于 Nikon Z 6II C 1.70。双端加载器会在主 EXPEED 6 加载 `Z62APP.BIN` 后，把同一存储卡槽位的副核模块 `Z62SLV.BIN` 发送到第二颗 EXPEED 6，并在副核上完成重定位、校验和入口调用。

**验证状态：** 双端加载器、副核模块加载和副核入口调用已由社区测试者真机验证成功（`Z62APP.BIN` + `Z62SLV.BIN` 双文件加载）。逐项测试矩阵（不同副核负载、连续运行时长、各失败路径）未逐项记录；仍建议在备份卡上测试，并保留恢复原厂固件的方法。

> 当前的双 E6 能力主要是**副核加载 + 共享内存/邮箱通信**，不是完整的跨核 RPC、信号量或中断框架。副核没有文件系统、菜单和摄像头 UI，需要主核模块配合完成文件、显示和用户交互。

## 组成与文件

| 路径 | 作用 |
| --- | --- |
| `z62_extensions/host/dual_host.h` | 主/副端共享的状态块、传输结构、状态码、cache 维护函数 |
| `z62_extensions/host/dual_master.h` | 主端逻辑：查找并分块发送 `Z62SLV.BIN`，等待副端准备目标缓冲 |
| `z62_extensions/host/slave_startup.c` | 副端启动/服务入口：接收请求、分配内存、接收镜像并调用加载器 |
| `z62_extensions/host/slave_loader.c`、`slave_loader.h` | `Z62S` 文件头校验、CRC、重定位、BSS 清零、入口调用 |
| `z62_extensions/sdk/slave.h` | 副核模块 ABI 与入口声明 |
| `z62_extensions/sdk/slave_peer.h` | `.z62_peer` 头部结构、主端读取辅助、cache clean/invalidate |
| `z62_extensions/plugins/slave_probe.c` | 最小副核模块示例 |
| `z62_extensions/tools/module.py --slave` | 编译副核可重定位模块 |
| `z62_extensions/tools/build_host.py --dual`、`build_slave.py` | 构建双端 host 主、副模块 |
| `z62_extensions/tools/build_package.py --dual` | 把双端 host 打包成可刷写的完整升级包 |

## 加载流程

1. 双端加载器在主机主模块启动并加载 `Z62APP.BIN` 后，按加载槽位查找同一卷根的 `Z62SLV.BIN`。
2. 主端读取 64 字节 `Z62S` 文件头，检查魔数 `Z62S`（`0x5332365a`）、ABI、目标、文件大小和内存需求（文件最大 4 MiB，模块镜像+BSS 最大 12 MiB）。
3. 主端把副核模块分块写入共享窗口，并设置副核状态块；副核启动服务分配连续内存、接收完整镜像。
4. 副核校验 CRC，按重定位表修正绝对指针，清零 BSS，刷新指令/数据 cache 后调用模块入口 `z62_main(const struct z62_slave_api *)`。
5. 入口返回 `0` 表示成功，状态变为 `Z62_SLAVE_LOADED`（0）；返回非零则为 `Z62_SLAVE_ENTRY_FAILED`（5）。

状态块和共享内存位置：

- 副核本地 RAM 基址：`0xc0000000`
- 主端访问副核 RAM 的 alias 基址：`0x40000000`，换算公式 `alias = 0x40000000 + (local - 0xc0000000)`
- 启动状态块：副核本地 `0xc1017de0`，主端 alias `0x41017de0`
- 状态字段：`request`（请求/镜像地址）、`status`、`image`（加载后的镜像地址）
- 状态值：`0=LOADED`、`1=BAD_HEADER`、`2=BAD_CRC`、`3=BAD_RELOC`、`4=BAD_MEMORY`、`5=ENTRY_FAILED`、`6=TRANSFER_FAILED`；加载中为 `-1=PENDING` / `-2=RECEIVING`
- 请求/可用标志：`Z62_SLAVE_REQUEST=0x5a363253`、`Z62_SLAVE_AVAILABLE=0x5a363241`
- peer 头部协议：`0x36324550`，版本 `1`

模块加载到的具体地址由运行时分配，不要把某次运行的地址写死到代码里；通过状态块/`z62_slave_peer_image()` 动态读取。

## 编写副核模块

副核模块是 freestanding ARM Thumb 模块，入口 ABI 为：

```c
#include "slave.h"
#include "slave_peer.h"

z62_slave_u32 z62_main(const struct z62_slave_api *api)
{
    if (!api || api->abi != Z62_SLAVE_ABI || api->target != Z62_SLAVE_TARGET ||
        api->size < sizeof(*api)) return 1;
    /* 副核逻辑 */
    return 0;
}
```

通过 `.z62_peer` 段发布 peer 头部（示例来自 `plugins/slave_probe.c`）：

```c
static _Alignas(64) volatile uint32_t mailbox[16];

__attribute__((used,section(".z62_peer")))
static const struct z62_slave_peer_header peer = {
    0x36324550u, 1u, sizeof(mailbox), (const void *)mailbox
};
```

- `.z62_peer` 被链接器放在模块镜像最前面（偏移 0），主端通过 `z62_slave_peer_image()` 读取该头部。
- 副核模块使用 `module.py --slave` 编译，输出魔数为 `Z62S`，CPU 架构为 Cortex-A7；不要用普通 `Z62M` 构建替代。
- 副核没有文件系统和 GUI；它需要把结果/状态放进共享内存，由主核模块读取、显示或写卡。
- 链接脚本限制模块镜像+BSS 大小；确保静态缓冲、栈和代码不要超过限制。
- 主副核共享数据必须遵守 cache 规则（见下文），不要依赖未刷新的缓存内容。

## 主核如何调用/通信

1. 主核模块可以包含 `slave_peer.h`，在确认双端 host 环境后调用：

```c
const volatile struct z62_slave_peer_header *peer = z62_slave_peer_image();
if (!peer) {
    /* 副核未加载、加载失败或尚未发布 peer 头部 */
}
```

2. `z62_slave_peer_image()` 会读取 `0x41017de0` 状态块，检查 `status==0`（LOADED）并校验镜像地址，然后返回副核镜像起始处的 peer 头部（主端 alias 地址）。
3. 通过 `peer->mailbox` 指向的共享缓冲交换命令、参数和结果；当前没有现成的跨核函数调用/RPC，主核写入请求后轮询结果，副核完成工作后写回结果。
4. 共享缓冲和状态字段遵循**单写者**原则；读写前后使用：
   - `z62_slave_peer_clean(addr, bytes)`（主/副核把数据清理到一致性点）
   - `z62_slave_peer_invalidate(addr, bytes)`（读取前使缓存失效）
   的语义，确保另一颗核能看到最新数据。
5. 主核操作副核共享内存时使用 alias 地址；副核使用本地 `0xcxxxxxxx` 地址。不要在副核模块中直接访问主核外设或文件系统。

## 构建和上机

### 1. 编译副核模块

```sh
python3 z62_extensions/tools/module.py z62_extensions/plugins/slave_probe.c \
  --slave --output artifacts/dual-e6-v1/Z62SLV.BIN --force
```

### 2. 生成双端加载器固件（需要官方固件、解密表和签名）

```sh
python3 z62_extensions/tools/build_package.py \
  --stock-package /path/to/Z6_2_0170.bin \
  --key /path/to/key.json \
  --sig /path/to/sig_z6ii.json \
  --dual --output artifacts/Z6_2_0170_dual.bin
```

也可以分别用 `build_host.py --dual` 和 `build_slave.py` 检查主/副 host 镜像；完整步骤和风险见[构建说明](building.md)。

### 3. 安装双端环境

1. 按构建说明用 `build_package.py --dual` 生成并刷入双端升级包；双端 host 与普通单端加载器不同。
2. 在存储卡根目录放置主核模块 `Z62APP.BIN` 和副核模块 `Z62SLV.BIN`（两者从同一槽位加载）。
3. 开机后进入正常运行界面，确认主核功能正常；主端会在后台加载 `Z62SLV.BIN`。
4. 可通过主核模块的 peer 邮箱读取副核结果，或在 QEMU 中检查状态块/共享内存。

## QEMU 验证

现有 QEMU 双镜像验证流程见 [工具与模拟器用法](TOOLS.md) 的 `qemu-expeed` 章节：

- 主端 host 使用 `master.bin`，副端 host 使用 `slave.bin`；
- 将 `Z62APP.BIN` 和 `Z62SLV.BIN` 复制到虚拟卡根；
- 通过 GDB/HMP 读取副端状态（主端 alias `0x41017de0`）和 peer 区，确认 `request`/`status`/`image` 及 `peer` 头部；
- QEMU 结果仅代表模型验证，最终仍以真机测试和恢复流程为准。

## 限制与排查

- **双端加载器仍是独立实验路径**：它不是普通单端 `release/Z62APP.BIN` 的组成部分；需要刷入双端 host 固件才会加载副核模块。
- **模块不被加载**：确认刷入的是 `--dual` 包、`Z62SLV.BIN` 位于与 `Z62APP.BIN` 相同的卡根卷、文件头魔数为 `Z62S`、ABI/目标匹配，且文件不超过大小限制。
- **入口失败（状态 5）**：副核 `z62_main` 返回了非零，或 ABI/target 检查失败；检查入口参数与返回值。
- **CRC/重定位/内存失败（状态 2/3/4）**：确认副核模块由 `module.py --slave` 生成、未损坏、镜像+BSS 不超过 12 MiB；重新编译并确认文件未被截断。
- **主端读不到 peer（`z62_slave_peer_image()` 返回空）**：确认状态为 `LOADED`、`.z62_peer` 段存在且位于镜像起始，且主核通过 alias 读取（不要使用副核本地地址）。
- **数据偶发不一致**：检查共享内存读写前后的 cache clean/invalidate 和写屏障，确保只有一个写者；当前没有跨核 RPC/信号量保证。
- 双端 host 修改了主、副两颗芯片的固件；真机测试前请备份卡和固件，并确保能够刷回官方固件。

---

# English

[中文](#双-expeed-6副核开发指南) | **English** | [Back to home](../README.en.md)

# Dual EXPEED 6 (second engine) developer guide

For Nikon Z 6II C 1.70. The dual host loads `Z62APP.BIN` on the primary EXPEED 6 and then sends `Z62SLV.BIN` from the same card slot to the second EXPEED 6, where the module is relocated, verified, and entered.

**Verification status:** Community testers have verified the dual host, second-engine module loading, and slave entry on a real camera (`Z62APP.BIN` + `Z62SLV.BIN` two-file loading). Detailed coverage (different slave workloads, long runs, every failure path) was not itemized; test on a backup card and keep a recovery path to stock firmware.

> The current dual-E6 support is mainly **slave loading + shared-memory/mailbox communication**, not a complete cross-core RPC, semaphore, or interrupt framework. The slave has no filesystem, menu, or camera UI; a primary module must handle files, display, and user interaction.

## Components

| Path | Purpose |
| --- | --- |
| `z62_extensions/host/dual_host.h` | Shared state block, transfer struct, status codes, cache helpers |
| `z62_extensions/host/dual_master.h` | Primary-side loader: locate and send `Z62SLV.BIN` in chunks |
| `z62_extensions/host/slave_startup.c` | Slave startup/service entry: receive request, allocate memory, load image |
| `z62_extensions/host/slave_loader.c`, `slave_loader.h` | `Z62S` header validation, CRC, relocations, BSS clear, module entry |
| `z62_extensions/sdk/slave.h` | Slave module ABI and entry declaration |
| `z62_extensions/sdk/slave_peer.h` | `.z62_peer` header, primary-side helper, cache clean/invalidate |
| `z62_extensions/plugins/slave_probe.c` | Minimal slave module example |
| `z62_extensions/tools/module.py --slave` | Build a relocatable slave module |
| `z62_extensions/tools/build_host.py --dual`, `build_slave.py` | Build dual-host master/slave images |
| `z62_extensions/tools/build_package.py --dual` | Package the dual host into a flashable firmware update |

## Load flow

1. After the primary host loads `Z62APP.BIN`, it looks for `Z62SLV.BIN` in the same volume/card slot.
2. The primary reads the 64-byte `Z62S` header and checks magic `Z62S` (`0x5332365a`), ABI, target, file size, and memory requirement (max file 4 MiB, max image+BSS 12 MiB).
3. The primary sends the slave image in chunks through the shared window and updates the slave state block; the slave startup service allocates contiguous memory and receives the full image.
4. The slave validates CRC, applies absolute-pointer relocations, clears BSS, flushes instruction/data caches, and enters `z62_main(const struct z62_slave_api *)`.
5. Returning `0` means success and status becomes `Z62_SLAVE_LOADED` (0); returning nonzero produces `Z62_SLAVE_ENTRY_FAILED` (5).

State and shared-memory locations:

- Slave local RAM base: `0xc0000000`
- Primary alias base: `0x40000000`; `alias = 0x40000000 + (local - 0xc0000000)`
- Boot state block: slave local `0xc1017de0`, primary alias `0x41017de0`
- Fields: `request`, `status`, `image`
- Status: `0=LOADED`, `1=BAD_HEADER`, `2=BAD_CRC`, `3=BAD_RELOC`, `4=BAD_MEMORY`, `5=ENTRY_FAILED`, `6=TRANSFER_FAILED`; loading uses `-1=PENDING`, `-2=RECEIVING`
- Request/available markers: `Z62_SLAVE_REQUEST=0x5a363253`, `Z62_SLAVE_AVAILABLE=0x5a363241`
- Peer header protocol: `0x36324550`, version `1`

The runtime load address is allocated dynamically; never hardcode an address from one run. Read it through the state block / `z62_slave_peer_image()`.

## Writing a slave module

A slave module is freestanding ARM Thumb with this entry ABI:

```c
#include "slave.h"
#include "slave_peer.h"

z62_slave_u32 z62_main(const struct z62_slave_api *api)
{
    if (!api || api->abi != Z62_SLAVE_ABI || api->target != Z62_SLAVE_TARGET ||
        api->size < sizeof(*api)) return 1;
    /* slave work */
    return 0;
}
```

Publish a peer header in `.z62_peer` (example from `plugins/slave_probe.c`):

```c
static _Alignas(64) volatile uint32_t mailbox[16];

__attribute__((used,section(".z62_peer")))
static const struct z62_slave_peer_header peer = {
    0x36324550u, 1u, sizeof(mailbox), (const void *)mailbox
};
```

- The linker places `.z62_peer` first in the image (offset 0); the primary reads this header through `z62_slave_peer_image()`.
- Build with `module.py --slave`; the output magic is `Z62S` and the CPU is Cortex-A7. Do not substitute a normal `Z62M` build.
- The slave has no filesystem or GUI; write results to shared memory for the primary module to read, display, or save.
- Respect the image+BSS limit; keep static buffers, stack, and code within bounds.
- Shared data must follow the cache rules below; do not rely on stale cached data.

## Calling / communicating from the primary

1. A primary module may include `slave_peer.h` and query the peer after confirming the dual-host environment:

```c
const volatile struct z62_slave_peer_header *peer = z62_slave_peer_image();
if (!peer) {
    /* slave not loaded, load failed, or peer header not published */
}
```

2. `z62_slave_peer_image()` reads the `0x41017de0` state block, checks `status==0` (LOADED), validates the image address, and returns the peer header at the start of the slave image (primary alias address).
3. Exchange commands, arguments, and results through `peer->mailbox`. There is no built-in cross-core function-call RPC yet: the primary writes a request and polls for a result; the slave writes results when done.
4. Shared fields have a **single writer**. Use:
   - `z62_slave_peer_clean(addr, bytes)` to clean data to the point of coherency;
   - `z62_slave_peer_invalidate(addr, bytes)` before reading stale cache lines.
5. The primary uses alias addresses for slave memory; the slave uses its local `0xcxxxxxxx` addresses. Slave modules must not directly access primary peripherals or the filesystem.

## Build and installation

### 1. Build the slave module

```sh
python3 z62_extensions/tools/module.py z62_extensions/plugins/slave_probe.c \
  --slave --output artifacts/dual-e6-v1/Z62SLV.BIN --force
```

### 2. Build the dual-host firmware (requires stock firmware, key, signature)

```sh
python3 z62_extensions/tools/build_package.py \
  --stock-package /path/to/Z6_2_0170.bin \
  --key /path/to/key.json \
  --sig /path/to/sig_z6ii.json \
  --dual --output artifacts/Z6_2_0170_dual.bin
```

`build_host.py --dual` and `build_slave.py` can also build and inspect the master/slave host images separately; see the [build guide](building.md) for details and risks.

### 3. Install the dual environment

1. Generate and flash the dual update package with `build_package.py --dual`; the dual host differs from the normal single-engine loader.
2. Put the primary module `Z62APP.BIN` and slave module `Z62SLV.BIN` in the card root (both are loaded from the same slot).
3. Boot the camera and confirm primary functions work; the primary host loads `Z62SLV.BIN` in the background.
4. Read slave results through the primary module's peer mailbox, or inspect the state block/shared memory in QEMU.

## QEMU verification

The existing dual-image QEMU procedure is described in the `qemu-expeed` section of [Tools and simulators](TOOLS.md):

- use `master.bin` for the primary host and `slave.bin` for the slave host;
- copy `Z62APP.BIN` and `Z62SLV.BIN` to the virtual card root;
- read slave state (primary alias `0x41017de0`) and peer memory with GDB/HMP, and verify `request`/`status`/`image` and the peer header;
- QEMU verifies only the model; real-camera testing and a recovery path remain required.

## Limitations and troubleshooting

- **The dual host is a separate experimental path**: it is not part of the normal single-engine `release/Z62APP.BIN`; the dual-host firmware must be flashed to load a slave module.
- **Slave not loaded**: verify the `--dual` package is flashed, `Z62SLV.BIN` is in the same card-root volume as `Z62APP.BIN`, the file magic is `Z62S`, ABI/target match, and size limits are respected.
- **Entry failed (status 5)**: the slave `z62_main` returned nonzero, or the ABI/target check failed.
- **CRC/relocation/memory failures (2/3/4)**: rebuild with `module.py --slave`, confirm the file is intact and image+BSS is within 12 MiB.
- **Primary cannot read the peer (`z62_slave_peer_image()` returns null)**: confirm status is `LOADED`, `.z62_peer` exists at image start, and the primary uses alias addresses rather than slave-local addresses.
- **Intermittent shared-data corruption**: check cache clean/invalidate and barriers around every shared access, and keep a single writer per field; there is currently no cross-core RPC/semaphore guarantee.
- The dual host modifies both EXPEED 6 firmware images; back up cards/firmware and keep a way to restore stock firmware before testing on hardware.
