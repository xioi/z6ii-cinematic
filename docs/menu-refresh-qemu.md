# Z6II 原厂菜单即时刷新 QEMU 实验（2026-12-04）

## 范围与输入

本实验在 `other_researches/qemu-expeed` 的 Z6II C1.70 模型中进行，不涉及真机，不加载 SDK 模块。输入 `out/eg1850_mas_01700` SHA-256 `632df40e82277403d75d726e75193515ebf4f2dd83058faf6a72eb9addcd384b`，QEMU 9.1.0 二进制 SHA-256 `1fc668c75af01dec14880b1d3290a56bf7fbb38371f95069edead1eac96dc8bf`。使用现有 QEMU/固件与设置数据，独立输出目录 `other_researches/qemu-expeed/out/menu_refresh_qemu/` 和 `menu_refresh_qemu_gdb/`。

启动命令（仓库内，QEMU 为绝对路径；4444 为本机 HMP 端口）：

```sh
CARD=0 QEMU="$PWD/.runtime/qemu-9.1.0/build/qemu-system-arm" \
  NK_HMP='tcp:127.0.0.1:4444,server,nowait' \
  scripts/emu/run_emulator.sh vnc=:1 out/menu_refresh_qemu_gdb \
  --interactive vnc=:1 --settle 25 --shot-dir out/menu_refresh_qemu_gdb
```

QEMU 实际启动并完成交接，主核 idle 存在，LCD 正常显示拍摄画面。HMP 的 `screendump ...png` 在此构建输出 P6/PPM；实验中使用现有 ffmpeg 转换为 PNG 后查看。

## 原厂二级页正常路径

HMP `sendkey m` 打开原厂回放菜单。向下四次到 `Image review`，右键进入原厂二级页，有 `On`、`On (monitor only)`、`Off`。原状态 `Off`，向上两次并 Return 后回到一级页，显示 `On`。证据截图为 `menu_refresh_qemu/review-right-view.png` 与 `review-on-view.png`。随后用原厂二级页恢复 `Off`，截图为 `review-restored-view.png`。这证实当前固件至少有“进入二级页、确认、返回后更新一级状态”的原厂路径，不是只能重新打开整个 MENU。

## 活动页与 widget 的静态/运行时对应

`0x1063F4C6` 从 `0xC181C598` 读队列对象，再调用 `0x1047442E`。后者取 `object[3] + (object[2]-1)*object[0]`；`object[2]` 才是元素数，不能把 `object[1]` 的容量当成元素数。本次主核 GDB 观测：队列对象 `0xC2CF25F8`，字段为 `[4,40,2,0xC2CF2610]`，当前元素位于 `0xC2CF2614`，指向回放根页 `0xC2B97544`。早期 HMP 脚本误用了容量，得到页指针零；该结果弃用，不能据此推断页面状态。

页对象前 11 word 为：

```text
0x00120002, 0xC2B97258, 0, 0xC1FA6EB4,
0x1096BD70, 0xB, 0, 0, 0, 0xC2D03AC0, 0xC1853944
```

即 kind 2、页号 `0x12`，`+0x24` 为 widget 容器，`+0x28` 为 header。header 为 `[0x1002,0x1188268C,0x117B9D8C,0x117C020C,0x117C8828,0x8000B]`，共 11 行。`Image review` 是零基 row 4，对应行首地址 `0x117C0268`，其 row value 为原厂 `0xD7`，不是通用 ON/OFF 状态码。

widget 容器 `0xC2D03AC0` 的 `+0x0C` 指向表 `0xC2DE1768`；`0x106378A2` 按 `row*32+column*4` 索引。row 4、column 0 对应 `0xC1FC93A4`，原值为 `[2,4,0xD1,0]`。这些是本次运行实例的地址，不可直接固化成通用 SDK 绑定。

## setter 静态路径与即时显示对照

`0x10639420` 读取 widget `+0x0C`，跳到 `0x1073E39E`。在当前 `+0x0C=0` 的状态下，后者将第二实参写入 `+0x08`，把 widget `+0x44` 置 1，并将 `+0x48` 指向对象的 `+0x44` 置 1；最后写回 `+0x0C`。这说明 setter 是“更新数据并标记更新”，并不单独证明 LCD 重绘。

试验仅通过 GDB 将 widget `+0x08` 从 `0xD1` 改为 `0xD2`，widget `+0x44` 和其关联对象 `0xC1FA6EB4+0x44` 置 1，等价执行上述当前分支的直接写入，不调用未验证切页函数。8 秒后截屏 `menu_refresh_qemu_gdb/after-widget-set-view.png` 仍显示 `OFF`，而 GDB 回读 `+0x08` 仍为 `0xD2`，不是被后台循环还原。之后原厂正常选择 ON，该值仍为 `0xD2`。因此本次已否定“仅写此 widget 状态与这两个 dirty flag 即可让当前一级行立即显示 ON”这一具体假设；它不等于所有 widget setter 均无效，也不证明任何其它页刷新入口。

GDB 普通函数调用因没有 ELF entry point 失败，widget 未被改变；未用伪造 ELF 绕过。HMP `xp` 的队列为只读检查，实际对象读取使用主核 GDB。活动页 `+0x18` 为零，不能把此前其它对象的“+0x18 事件 2 刷新”直接套用到这个页面。实验结束时通过原厂路径恢复 OFF，随后退出菜单并正常 `quit`，未留下 QEMU 进程。

## 原厂生命周期同步追踪与自定义页槽

随后在同模型以同步 GDB hardware breakpoint 记录 `0x1063D9BE`、`0x1063CFCC`、`0x1063D8D2`、`0x10639420`，输入过程逐步截图核对。正确 `Image review` 路径显示：进入二级页时 `NAV kind=2,id=0x1F`，目标对象 `0xC2B97780`；选择 ON 返回时 `NAV kind=2,id=0x12`，根页 `0xC2B97544` 再次执行 `0x1063CFCC`，并通过该页 callback 重建/设置 widgets。该轮未命中 `0x1063D8D2`，不能将它当成所有页面必经步骤。原始日志为 `other_researches/qemu-expeed/out/menu_lifecycle_trace/sync.log`，关键截图为 `image-review-selected-view.png`、`image-review-child-view.png`、`image-review-native-on-view.png`。早期异步 GDB 脚本未留下事件，不能用作阴性证据；中间误开 `Playback display options` 的记录由后续截图明确区分。

`Image review` 模板 header `0xC1853A7C` 为 `[0x100A,0x118827DC,0x117BB06C,0x117C06F8,0x117C88DC,0x00030003]`，callbacks `0x1096BE9C` 为 `[0x106E33F5,0x106E343F,0x1063E3FD,0x106E3443,0]`。每行 7 words、16 个事件项，事件表第 14 项为 `0x31B`。选择回调只写配置，相关选择事件保留 `dest=0x436`，由框架返回父页并重建，不由业务回调手动刷新已销毁的 widget。

QEMU 主核核实页表基址数组 `0xC201BDD8`，其 kind 2 基址为 `0xC2B9722C`；索引 0 的 11 words 全零，可作为自定义页槽。真正的 setup 页是 `(kind=2,index=0x1ED)`，即 `0xC2B9C6E8`，首字 `0x01ED0002`、callbacks `0x1096E2A0`、header `0xC1853E24`。旧 `MODULE_CONFIG_SETUP_PAGE=0xB2BBC6C8` 在该运行实例中全零，不是 setup 对象；旧 `0x1063DD8B` 调用也位于 wrapper 内部而非入口。新的通用绑定应通过已核实的纯查页函数 `0x10620CCF` 获取 `(2,0)` 与 `(2,0x1ED)`，并检查签名后，从自定义 callback 调 wrapper `0x1063DD8B(2,0)`。在完成实际自定义模块 QEMU 验证前，这仍是实现候选，不宣称真机安全。

## 通用 SDK 与 RAW 隔离测试（后续实现）

实现 `z62_extensions/sdk/native_menu.h`：通过 `0x10620CCF` 查 `(2,0)` 自定义槽与 `(2,0x1ED)` setup 父页，校验原厂 `Image review` header/callback/event 模板，构造自有 rows/maps/events/callbacks，并调用 wrapper `0x1063DD8B(2,0)`。选择回调只运行业务 action，选择事件改为 `dest=0x436`，让原厂框架返回 setup 并重建一级页。`z62_extensions/plugins/menu_sdk_test.c` 提供独立 ON/OFF 内存测试；RAW 生产配置在 `module_config.h` 中复用同一接口，不再调用旧 `0x1063DD8B` 内部地址、旧 setup 地址或自行刷新 widget。

首次修正版 `ram-v3` 已能显示 ON/OFF、选择后返回刷新、再次进入保留选中项。期间修正了把自有存储地址误当原生页地址的前置校验错误。标题处理曾尝试动态 ASCII ID、帮助位/描述、初始化与后置 setter，均未能正确显示自定义标题；这些实验没有并入最终导航依赖。最终允许 `title_id=0`，清空标题描述，避免错误帮助文本且不再阻塞安装。旧 `menu_locale` 地址检查与当前 QEMU 实例不符；新增全语言文本复制需要约 6.1 MB 原文加索引，静态/动态注册尝试均未形成可用标题功能，相关未使用实验文件已移除。自定义标题仍是明确未解决项。

最终通用测试使用 `out/menu_sdk_qemu_v13/`：`child-view.png` 为空白标题的 ON/OFF 页，`after-on-view.png` 为返回后的 `SDK menu test / ON`，`reopen-view.png` 为默认选中 On，无修改返回也正常。RAW 隔离测试 `--raw-menu-test --no-loaded-indicator` 使用内存状态，不安装 RAW hooks、不访问卡配置；`out/raw_menu_only_qemu_v2/child-view.png`、`after-off-view.png`、`reopen-off-view.png`、`after-on-view.png` 证明 RAW 行的 ON/OFF 选择、返回刷新和选中恢复。`tools/qemu_module_image.py` 负责将模块重定位到 `0xD1000000`，通过现有 `drive_poweron.py` RAM loader 在虚拟时间 11 秒加载、12 秒调用；没有改写原厂 flash。

完整 `--raw12-video` 候选虽然成功构建，但在现有 40 秒虚拟窗口中入口未返回，QEMU 驱动报告 `VTIME-ERROR a pause came while the payload at t=12s ran`，因此完整 RAW 引擎的菜单回归**未通过/未完成**。该问题没有被隔离测试掩盖。另在通用/RAW 会话中，退出后再次按 MENU 未在 8/25 秒观察窗口显示菜单。未加载模块的原厂对照 `out/menu_reopen_baseline/after-third-menu-view.png` 在三次 MENU 后也仍显示拍摄页，说明该现象不是新增模块独有，但不能据此证明完整菜单往返正常。未进行真机测试。

## 真机 v1 反馈与 v2 修正

用户真机报告：配置项已经实际控制 ZRV 录制；设为关闭时不生成 ZRV。但一级行不随二级选择刷新，且自定义页返回后的分类边栏/左键焦点异常。根因之一是 `Z62_USER_CONFIG_OK=0x043A0080`，不是 0；旧 `module_config_raw_set()` 把该值原样返回，通用菜单将配置成功误判为 action 失败。v2 将该值转换为 0，配置写失败仍返回原错误。v2 模块 SHA-256 `9521e3cf494fae4438514fd452d242883e84ef81d6484f4a944770ffcbf16608`，说明见 `artifacts/raw-menu-camera-v2/README.md`，待真机复测。

边栏问题在 QEMU 的 RAW 隔离测试重现：返回后左键错误进入自定义二级页，断点显示 RAW 根回调收到 `b=0x257` 而不是左键 `0x256`；页栈已回到 setup。原厂 `Image review` 对照在相同操作中正常聚焦分类栏，证据为 `other_researches/qemu-expeed/out/menu_original_left_control/left-after-return-view.png`。显式 setup 返回、分类根页重建均无改善，已撤回；`0x440` 页槽运行时并非全零，也未采用。`+0x14` 高位可由当前行索引解释，不作为焦点证据。该焦点恢复问题仍未解决，需要继续跟踪原厂输入焦点状态；v2 不宣称修复该项。

## v3 事件绑定修正与 QEMU 通过项

继续在公共分发点 `0x10450D9A` 记录原厂输入：原厂返回后左键也出现 `event=0x257`，但原厂 callback 是 `0x1063E0D9`、destination 为 1；自定义实现却把它绑定为打开二级页。原厂 OK 实测为 `0x27E`，右键为 `0x258`。因此最终修复不是保留更多事件，而是缩小绑定：根菜单仅把 `0x258/0x25D/0x27E` 交给自定义回调，二级页仅覆盖 `0x258/0x25C/0x25D/0x27E` 的选择处理，不再覆盖 `0x257/0x270/0x271`。这属于通用 `menu.h`/`native_menu.h`，不是 RAW 特例。

早先关于父页链接的观察和清理实验没有解决该问题，已撤回；没有用额外事件覆盖或显式重建分类页。`other_researches/qemu-expeed/out/menu_original_dispatch/dispatch.log` 保存原厂分发记录。`out/raw_menu_narrow_events_qemu/` 中 `off-selected-view.png`、`after-off-view.png`、`sidebar-off-view.png` 分别证明下移选择、返回刷新和分类焦点。`out/raw_menu_ok_qemu/` 证明 OK 打开，且 `back-sidebar-on-view.png` 证明无修改返回后左键仍进入分类栏。v3 真机候选 SHA-256 `48c3e66cb538eb6cce543f7d2cf4e7f65d966bf8b2c4c20534637e814a717a3d`，待真机复测。空白标题与完整 RAW 初始化超时仍是独立未解决项。

## RAW10 三选项菜单隔离复测

首个 10bit 候选 `b0f078f8375fc7438bc66bd844da477b42346fde9fc96da40c6a06cb7f6ec93a` 能切换并恢复 10bit 选中状态，但 `out/raw10_menu_qemu/raw10-child.png` 对应实测只有 12-bit 动态标签可见，OFF 与 10bit 原生文本 ID 在三项模板中为空。另发现 12-bit 使用动态槽 256，会与启用加载提示时 RAW 根菜单的第二行冲突。因此三项改用独立动态槽 257/258/259，不再依赖这些原生文本 ID。

修正版 `--raw-menu-test --no-loaded-indicator` 模块 SHA-256 为 `603ee6c4da36d111a469bef87cb1c79943747fc6d1eafd01e9bc618df7fd3559`，证据位于 `other_researches/qemu-expeed/out/raw10_menu_qemu_v2/`：三项 OFF/12-bit/10-bit 全部显示；选择 10bit 后根菜单为 ON，重进选中 10bit；选择 OFF 后根菜单为 OFF，重进选中 OFF；恢复 12bit 后为 ON，左键仍进入分类栏。另以启用加载提示的 `--raw-menu-test` 组合复测，模块 SHA-256 为 `ca3d54d2b2926dda255c9bbbd319508c4a7b6c61da689c89b1865090d2129ebd`；`out/raw10_menu_loaded_qemu/` 证明两行根菜单与三项位深标签共存，没有槽覆盖。这些测试仍是内存状态隔离测试，不访问持久化配置、不安装 RAW hooks，也不证明降位和 NEF 压缩已在真机运行。完整 RAW 引擎的既有初始化超时边界不变。

## 下一步

先解决自定义原生标题注册，再对完整 RAW 引擎的初始化超时做独立定位，并完成原厂 MENU 往返对照。只有这些完成后，才可把完整 RAW 候选描述为 QEMU 菜单回归通过。

## 左侧纵向图标栏修复（2026-12-25）

QEMU 页表内存对照确认：原厂二级页（如 `Image review`，page id `0x1F`）的 `page[1]` 指向共享菜单容器 `(kind=2,id=1)`（page 数组基址 `0xC2B9722C` 后偏移 44 字节，首字 `0x00010002`），不是父页指针。`z62_native_menu_show_parent()` 改为写入该容器后，自定义二级页左侧纵向图标栏恢复；返回仍由导航栈与事件 `dest=0x436` 完成。另将 `native_menu.h` 的 `0x1200` 动态标签判定限制在 `Z62_MENU_SLOT..Z62_MENU_SLOT+Z62_MENU_ROWS-1`（255–297），避免绝对原生文本 ID（如 `0x35D/0x35E`）被误作动态槽而显示空白；保留 `header[0]=stock_header[0]`（`0x100A`）以匹配原厂面板底色。QEMU 证据目录：`out/menusdk_old_qemu`（旧实现无左栏无文字）、`out/menusdk_varA_qemu`（仅文本修正，有文字但无左栏）、`out/menusdk_exp_qemu`（两者修复，左栏与文字恢复并可选 On 返回显示 ON）、`out/wave_fix_qemu`（`--waveform` 构建，照片拍摄菜单 `Histogram display` 子页显示 `HIST/WAVE/RGB`，左栏保留，选 WAVE 返回行值为 WAVE）。细节与构建哈希见[研究笔记](research-notes.md)对应条目；真机待验证。
