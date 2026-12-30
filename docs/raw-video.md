**中文** | [English](#english) | [返回首页](../README.md)

# RAW 视频（ZRV v13）

RAW 视频使用 `--raw12-video` 构建，将连续 RAW 帧保存为 ZRV v13 文件。EI 曝光指数见[曝光指数（EI）模式](exposure-index.md)。推荐在相机菜单中选择 12bit，并优先使用已通过 1080p60 真机验证的 MXIC 写窗口构建（见下方步骤）。启用[录像时长扩展](recording-duration.md)（`--movie`）后，只录 RAW 时按 `ZRV card` 的剩余容量估算。同卡混录时合计两路码率，分卡混录时取两张卡可录时间的较短值（真机待测）。压缩率随画面变化，正式拍摄前仍应短时试录并检查文件。

## 当前验证状态

- **1080p60 12bit：已验证可用。** 在 CFexpress A 卡、启用 MXIC 写窗口的直接写构建下，单 ZRV 长录正常；`Suppress MOV=On` 只写 ZRV，较早约 27 秒长录为 1600/1629 有效帧（约 98.2%，58.9 fps）。
- **同时录制 MOV/MP4：已验证可用。** `Suppress MOV=Off` 下混合录制约 113 秒：`DSC_1086.MOV` 为 1920×1080 60000/1001、6774 帧、113.013 秒，完整解码通过；ZRV 为 6662 条记录、6661 个有效帧，仅 1 个缺帧占位。混合录制必须使用 direct write + MXIC 窗口；ZRV 若走文件服务会占满文件服务队列并导致原生 MOV 写入异常。ZRV 文件序号会持久化到 `Z62MOD.CFG`，后续录制直接从下一个空序号开始，启动约 10–30ms；仅首次升级或配置缺少序号时会扫描一次已有 ZRV 文件（约每个文件 0.3s，已有 8 个文件约 2.6s）。
- **4K RAW（3840×2160，12-bit）。** 本分支的 `nightly` 和 `release` 默认启用预览源直连，采用每槽 10 MB 的动态输出配置。以下真机结果来自移植前的 ZRV v14 开发版。四槽短测中，23.976 fps 的 V018 有效帧为 165/165，29.97 fps 的 V019 为 580/619。V022 的 9 MB 诊断版实测分到七槽，193/193 个位置都有载荷。10 MB 版默认关闭九区探针。移植后的 V028（ZRV v13）分到七槽，但音频缓冲未分配，首帧写入耗时 396 ms，随后丢帧并提前停录。最新整合构建、长录和 4K 混录 MOV 仍待真机验证。
- 早期 1080p24 / 1080p30 可使用 SD 卡录制的记录仍保留，但不等同于当前 1080p60 CFexpress 验证结论。

**仅插 SD 卡时。** `ZRV card = Auto` 实际打开 B 卷后，ZRV、RST 和 B 卷启动诊断使用原厂文件服务，跳过 CFexpress 的 MXIC 控制。旧版曾在只插 SD 卡录制 4K 30p 后出现粉色噪声和卡死。关闭 SD 路径的 MXIC 控制后仍收到粉屏反馈，故障原因未明。9 MB 动态槽版 V024 在 SD 卡上实际使用七槽，用户确认停录无粉噪。90 个时间线位置仅 33 个有画面，约 10.99 fps。请勿依赖该组合正式拍摄。

**双槽隔离测试。** 仅在显式指定 `--raw12-video-uhd-two-slot-probe` 的构建中，4K 直连从通用池 0 和 1 各申请一个 10 MB 输出槽，任何目标卡均使用双槽。无法取得两槽时中止 RAW 启动。B 卷写完 ZRV 文件头后，模块在采帧前尝试写入并关闭独立的 `RVSxxx.BIN`。用 `python3 tools/analyze_zrv_source.py RVSxxx.BIN` 读取，原因码 `0x0000` 表示启动快照。该文件单独编号，未必与 ZRV 同号。实机仅插 SD 卡录制 4K 30p，两段短片均正常停录，未报告粉屏。两段有效帧率分别为 8.99 和 8.35 fps，均有大量缺帧。槽数、内存来源和启动写入时序同时变化，仍不能确定粉屏原因。

**Class 45 双槽对照。** `--raw12-video-uhd-class45-probe` 启用同样的 4K 双槽测试，两个 10 MB 输出槽分别占用独立的 Class 45 块。不能取得两块时中止 RAW 启动，不向其他池申请输出槽。仅插 SD 卡，保持 Auto、4K 30p、12 位、Suppress MOV 开启。短录并观察停录后能否恢复预览。保留 RVS、RST 和 ZRV。成功启动时 RVS 中应有两条 Class 45 分配。V023 真机短录确认两块均来自 Class 45，停录后预览正常恢复。85 个时间线位置中仅 27 个有画面，约 9.52 fps。单次短测无法确认长录稳定性或多槽粉屏原因。

**首段早停排查。** `nightly` 或显式加 `--raw12-video-startup-probe` 的诊断构建在 ZRV 的 MXD1 页记录前 12 次分块写入。请配对保留同名 ZRV 和 RST。用 `python3 tools/analyze_zrv_source.py Z62Vxxx.ZRV Z62Vxxx.RST` 查看 `stream.startup_writes`。原厂状态退出时间是模块首次观察到的时间。双槽版的两段 SD 实录均取得 12 条计时记录。CFexpress V032 首帧的首个 2 MiB 分块耗时 368.742 ms，下一段 V033 仅 12.519 ms。原厂停录触发条件仍未确定。

**9 MB 无预写对照。** V035 真机短测取得七槽和音频缓冲，首帧写入 35.629 ms，208/208 个位置均有画面，用户未观察到卡顿。单次结果不足以确认首录问题已解决。 在 release 配置上加 `--raw12-video-startup-probe --raw12-video-uhd-9mb-probe`。4K 直连的每槽净载荷改为 9,000,000 字节，保留动态 2–8 槽、音频预留和首写计时。不会创建或清理 `Z62Wxxx.BIN`。仅插 CFB，保持 4K 30p、12 位、A 或 Auto、Suppress MOV 开启。冷启动后短录两段，保留两组 ZRV 和 RST。实际槽数以 RST 为准。硬件超限停写尚未验证，避免用高噪声或高细节画面测试。

**CFexpress 首写对照。** V034 真机短测中，待机预写共用 93.880 ms，首帧写入 28.303 ms，151 个位置均有画面，用户确认未卡顿。V034 使用保留文件的旧版，自动清理版待真机验证。显式加 `--raw12-video-cfb-warmup-probe` 和 `--raw12-video-startup-probe`。仅插 CFB，把诊断模块放在 A 卡根目录，开机前保存 4K 30p、12 位 RAW、A 或 Auto、Suppress MOV 开启。每次加载模块后，待机时最多尝试一次，按顺序检查 A 卡的 `Z62W000.BIN` 至 `Z62W015.BIN`，跳过已检测到的文件。新版写入带本次标记的 4096 B 文件头及 2 MiB 零数据。关闭成功后，只有回读确认长度、标记与编号符合且仍处于待机时才尝试删除本次文件。已有文件保留。请预留这些文件名，测试时避免并发改写。等待预览稳定至少 3 秒且卡灯熄灭后再录两段。过早开录可能跳过测试或等待正在执行的写入。检查两段的 `stream.startup_writes.cfb_warmup`，同一次加载沿用同一份结果。对比 `status`、`payload_ms` 和每段的 `chunks[1].write_ms`。`cleanup=deleted` 表示删除后已查验文件不存在。写入异常、校验失败或开录过早时可能留下文件。

**4K 短录步骤。** 在视频菜单选择 2160p 24p 或 30p，在模块菜单选择 `RAW video = 12-bit`、`ZRV card = A (CFB)` 和 `Suppress MOV = On`。短录后检查 ZRV 和 RST。若报 `0x3002`，检查启动分配记录。

**4K 直连容量与风险。** `--raw12-video-direct-source --raw12-video-uhd-10mb` 将 3840×2160 的 NEF 输出净载荷限制设为每槽 10,000,000 字节，按实际分配保留 2–8 个槽。少于两槽时释放并停止启动。启用音频时，从通用池 1 追加视频槽前会为 PCM 和分配开销预留 3,274,239 字节。V029–V031 真机均取得六槽和音频缓冲。第一段首帧写入 397 ms，录制提前退出。连续再录两段均正常。早停原因待查。回调报告零长度或超限时丢弃该帧，启用跟踪时记录 `0x330b`。硬件写入边界尚未验证，回调无法防止越界。短测结果不能保证高噪声或高细节场景下的写入安全。

## 1080p60 录制步骤

1. 使用本分支的 [release 构建](building.md)生成 `Z62APP.BIN` 并安装。旧版发布包可能不含 4K 直连。
2. 在模块菜单确认 `RAW video = 12-bit`、`ZRV card = A (CFB)`。只录 ZRV 选 `Suppress MOV = On`；同时录制 MOV 选 `Suppress MOV = Off`。
3. 进入 1080p60 视频模式并按录像键录制；停止后 ZRV 和（混合模式下的）MOV 写入 CFexpress 卡。首次升级后的第一次录制会扫描一次已有 ZRV 文件，可能比 MOV 晚约 2 秒开始；之后序号持久化，ZRV 与 MOV 基本同时启动。
4. 使用下方转换器或 `tools/zrv_to_dng.py` 检查 DNG/音频；首次使用先短录并确认文件与丢帧统计。

## ZRV 文件与位深

ZRV v13 是相机写出的连续 RAW 容器，不是 DNG，也不是可直接播放的视频。它保留帧记录、时间/写入诊断信息以及可选的音频和白平衡元数据。相机菜单提供 OFF、12bit、ZRV card 与 Suppress MOV；当前采集固定为 12bit。v13 头部的有效位深字段用于让转码器解释数据范围，并兼容读取旧版本实验文件。

## 使用 Rust 版本 `zrv_converter` 转码

`zrv_converter/` 提供共享转换库、命令行程序 `zrv-converter` 和 egui 图形界面 `zrv-converter-gui`，不依赖 Python。它将 ZRV v13 解码为未压缩 Bayer DNG 序列，支持 12bit、逐帧白平衡元数据、WAV 音频导出和丢帧补偿；不会直接生成 MOV/MP4，也不会对画面做去马赛克或自动白平衡校正。

### 获取与启动

在项目 GitHub Release 提供的转换器附件中，按电脑选择 Windows x86_64、macOS Intel x86_64 或 macOS Apple Silicon arm64 压缩包。解压后包含 CLI、GUI、中文说明及色彩配置文件。Windows 运行 `zrv-converter-gui.exe`；macOS 在解压目录运行 `./zrv-converter-gui`。当前发布包未签名或公证。

也可从源码编译，在仓库根目录运行：

```sh
cd zrv_converter
cargo build --release --features gui --bins
./target/release/zrv-converter-gui
```

两个程序生成在 `zrv_converter/target/release/`；Windows 文件名带 `.exe`。详细编译及发布说明见 [Rust 转换器 README](../zrv_converter/README.md)。

### 图形界面

1. 选择输入的 ZRV 文件。
2. 选择 DNG 输出文件名前缀，例如新建输出目录中的 `frames.dng`，实际生成 `frames-0001.dng` 等文件。
3. 如需音频，在「音频 WAV」中选择输出路径；未选择时不导出音频。
4. 选择「丢帧处理」：默认「复制上一帧」，也可选择「跳过」。按需设置色彩配置、帧数限制及覆盖选项。
5. 点击「开始转换」，完成后查看丢帧数量和比例、补帧、跳过及源数据重复统计，再将 DNG 序列导入支持 RAW 的软件处理。

只需检查文件时，选择输入后点击「仅分析丢帧 / 重复帧」，无需选择输出路径。CLI 对应命令为 `./zrv-converter /path/to/Z62V000.ZRV --probe`。转换报告区分全片与本次转换范围；设置帧数上限后，本次范围截至最后输出的原始帧号。重复数据不直接计为已确认丢帧，详细字段见 [转换器统计说明](../zrv_converter/README.md#丢帧与重复帧分析)。

### 命令行

以下命令在解压目录执行；Windows PowerShell 将 `./zrv-converter` 换为 `.\zrv-converter.exe`。

```sh
# 转换 DNG，并导出音频；默认复制上一帧补偿丢帧
./zrv-converter /path/to/Z62V000.ZRV \
  --output /path/to/output/frames.dng --wav /path/to/output/audio.wav

# 跳过缺帧
./zrv-converter /path/to/Z62V000.ZRV \
  --output /path/to/output/frames.dng --dropped-frames skip

# 小样本转换：最多输出 100 幅 DNG（包含补帧）
./zrv-converter /path/to/Z62V000.ZRV \
  --output /path/to/output/frames.dng --limit 100

# 仅导出音频
./zrv-converter /path/to/Z62V000.ZRV --wav /path/to/output/audio.wav
```

默认色彩配置嵌入程序，无需另行选择。`--color-profile PATH` 可指定配置 JSON，`--black-level N` 可覆盖黑电平，`--force` 允许覆盖同名输出。ZRV 中的白平衡增益会用于各帧 DNG 的 `AsShotNeutral`；没有白平衡记录时使用配置中的默认值。

丢帧补偿依据 ZRV 的缺帧记录：`--dropped-frames duplicate-previous`（默认）复制最近有效帧的像素和白平衡，支持连续缺帧及末尾缺帧，不进行运动插值。开头没有上一帧的缺帧会跳过；全片没有有效帧时不输出 DNG。`skip` 模式不补帧，文件名保留原始帧号间隙。CLI 的 JSON 报告包含输出总帧数、补帧数、开头缺帧数及文件哈希。

WAV 始终按完整录制时间轴导出，不随 `--limit` 或跳过模式缩短。若把跳过模式的 DNG 当成无间隙序列播放，画面时长会缩短；开头缺帧也需要按原始帧号对齐音频。建议先转换少量帧检查颜色和位深，再导出完整序列。

## 使用 `zrv_to_dng.py` 转码

`tools/zrv_to_dng.py` 将 ZRV v13 逐帧拆解、解码并写为未压缩 DNG 序列。每个 DNG 保存一幅 Bayer RAW 图像；工具不会把序列重新编码成 MOV，也不会对 RAW 做降噪、去马赛克、色彩渲染或自动白平衡校正。应在支持 RAW/DNG 的软件中继续处理这些文件。

在仓库根目录运行 Python 参考实现：

```sh
python3 tools/zrv_to_dng.py /path/to/Z62V000.ZRV --output /path/to/frames.dng
```

输出将采用 `frames-0001.dng`、`frames-0002.dng` 这样的序号文件名。输出路径指定的是文件名前缀；建议先创建独立输出目录，确保磁盘空间足够，并避免与已有帧文件重名。加 `--limit N` 可只转换前 N 个有效帧，适合先做小样本检查；加 `--force` 才会覆盖已存在的同名 DNG。

转码器默认读取 `tools/z62_liveview_color_profile.json`，并在报告中记录输入哈希、帧序号、位深、色彩配置和每帧输出哈希。可以通过 `--color-profile PATH` 指定其他兼容的色彩配置；用 `--black-level N` 按 DNG 输出码值覆盖黑电平。12bit 输出使用对应的 12bit 范围；旧版 10bit 实验文件的兼容处理保留在转换器中。没有 ZRV 白平衡记录时使用色彩配置中的默认值；存在开录初始白平衡及逐帧更新记录时，转码器将其映射到对应帧的 DNG `AsShotNeutral`。这只是写入 RAW 元数据，最终颜色仍由 RAW 解码器和色彩配置决定。

可选参数：

```text
--output PATH          DNG 文件名前缀和输出位置
--wav PATH             另行导出容器中的立体声 PCM 音频 WAV
--color-profile PATH   指定 DNG 色彩配置 JSON，默认使用 tools/z62_liveview_color_profile.json
--black-level N        覆盖输出 DNG 黑电平
--limit N              限制转换的有效帧数，0 表示不限制
--force                允许覆盖目标文件
```

只导出 WAV 时可省略 `--output`；若同时转 DNG 和导出音频，则同时提供两项。WAV 通过同一容器解析流程导出，缺失的音频样本以静音补齐。ZRV 中没有完整 PCM 负载时会报错。

脚本拒绝非 v13、损坏的记录、未知位深和超出所声明白电平的帧。若转码中断，检查终端错误和已生成帧，不要将部分输出当成完整序列。若颜色不正确，先确认使用了匹配机型/RAW 路径的色彩配置，并在 RAW 软件中检查 CFA、黑电平、白电平和 `AsShotNeutral`；转码器不会自动保证所有软件的渲染一致。

## WAV 音频示例

```sh
python3 tools/zrv_to_dng.py /path/to/Z62V000.ZRV \
  --output /tmp/zrv-frames.dng \
  --wav /tmp/Z62V000.wav
```

## RST 诊断文件

**UHD 直连校验，当前构建真机待测。** 提交前检查保持不变。回调码为 `0x42192C02` 且长度在 1 至输出容量之间时，即使回调时源哈希变化也送入写队列，并在可用的跟踪记录中标记 `0x330C`。无跟踪记录时采用相同判定。异常长度和未识别回调码分别记 `0x330B` 和 `0x330D` 并丢帧。`--raw12-video-tear-probe` 仅为 3840×2160 增加九区采样。画面可能撕裂或无法解码，请勿用于正式拍摄。建议拍摄有竖直边缘的横向运动片段，控制在 10–12 秒，避免 512 条跟踪记录覆盖开头。

配对分析下方的 ZRV 和 RST 后，查看顶层 `review_ordinals`。列表按 ZRV 时间轴从 1 开始，逐帧对照前后各一帧；若播放器从 0 起算且保留缺帧位置，帧号减 1。`direct_check.changed_blocks` 给出九个采样块中发生变化的块、变化字节数与首末变化位置。纵向为从 0 起算的裁剪图像行号，横向为从 0 起算的行内 RAW 字节偏移。额外两列变化只作记录。标记和采样均不能证明撕裂。

直连模式下，`direct_source.source_changes` 列出提交后检测到源采样变化的帧。新版实验模块还会在 `check.changed_rows_pct` 中标明变化的采样行（画面高度的 25%、50%、75%），`notifications_to_check` 为通知至回调校验时的通知序号增量。旧记录没有这些细节。采样变化无法确定 NEF 实际读到了哪些像素。

若录制时另有生成 RST 跟踪文件，可单独分析或与 ZRV 配对：

```sh
python3 tools/analyze_zrv_source.py /path/to/Z62V000.RST
python3 tools/analyze_zrv_source.py /path/to/Z62V000.ZRV /path/to/Z62V000.RST
```

RST 用于诊断采集和写入行为，不是转码输入；普通 ZRV 转 DNG 不需要 RST。启用写速基准或录像期队列跟踪会写入诊断数据，使用前应阅读对应构建说明和模块生成的上机提示。
---

# English

[中文](#raw-视频zrv-v13) | **English** | [Back to home](../README.en.md)

# RAW video (ZRV v13)

RAW video uses a `--raw12-video` build and stores continuous RAW frames in ZRV v13. For Exposure Index (EI), see [Exposure Index (EI) mode](exposure-index.md#english). Select 12-bit in the camera menu and use the MXIC write-window build that has been validated for 1080p60 (see the steps below). With the [recording duration extension](recording-duration.md#english) (`--movie`), RAW-only recording uses the free space on the selected ZRV card. Mixed recording uses the combined rate on a shared card or the shorter of the two card estimates on separate cards. Split recording awaits camera testing. Compression varies with the scene, so make a short test and inspect the files before important use.

## Current verification status

- **1080p60 12-bit: validated and usable.** With a CFexpress A card and the direct-write build with the MXIC write window, ZRV-only recording works; an earlier ~27-second run with `Suppress MOV=On` produced 1600 valid frames out of 1629 (about 98.2%, 58.9 fps).
- **Simultaneous MOV/MP4 recording: validated and usable.** With `Suppress MOV=Off`, a mixed recording of about 113 seconds produced `DSC_1086.MOV` at 1920×1080 60000/1001, 6774 frames, 113.013 s, decoding cleanly; ZRV contains 6662 records with 6661 valid frames and only one missing-frame placeholder. Mixed recording must use direct write + the MXIC window: routing ZRV through the file service saturates that queue and makes the native MOV writer fail. The ZRV file sequence is persisted in `Z62MOD.CFG`, so later recordings start directly from the next free index (~10–30 ms). Only the first run after installation or with a missing saved index scans existing ZRV files once (about 0.3 s per file, ~2.6 s for 8 files).
- **4K RAW (3840×2160, 12-bit).** The `nightly` and `release` profiles on this branch use direct preview input and dynamic 10 MB outputs. These camera results come from the earlier ZRV v14 development builds. Four-slot clips yielded 165/165 valid frames at 23.976 fps (V018) and 580/619 at 29.97 fps (V019). V022 allocated seven 9 MB slots and recorded 193/193 payloads. The 10 MB builds disable the nine-region probe by default. After the port, V028 (ZRV v13) obtained seven slots but no audio buffer. The first write took 396 ms, followed by dropped frames and an early stop. The integrated build, long recordings and simultaneous 4K MOV recording still need camera testing.
- Earlier results showing 1080p24 / 1080p30 on SD cards remain recorded, but they do not represent the current 1080p60 CFexpress result.

**SD only.** When `ZRV card = Auto` opens volume B, the ZRV, RST and volume B startup diagnostics use the native file service without CFexpress MXIC control. A previous build showed pink noise and froze after a 4K 30p recording with only an SD card inserted. Pink noise was reported again after disabling MXIC control on SD. The cause remains unknown. In SD trial V024 the 9 MB build used seven dynamic slots and the operator reported no pink noise after stopping. Only 33 of 90 timeline positions contained images, about 10.99 fps. Avoid relying on this setup for production work.

**Two-slot diagnostic.** Builds with `--raw12-video-uhd-two-slot-probe` request one 10 MB output from each generic pool for direct 4K capture on either card. RAW startup stops if either allocation fails. On volume B, after writing the ZRV header and before capturing frames, the module attempts to write and close an independently numbered `RVSxxx.BIN`. Read it with `python3 tools/analyze_zrv_source.py RVSxxx.BIN`. Reason `0x0000` indicates a startup snapshot. Two short 4K 30p clips recorded with only an SD card inserted stopped normally with no reported pink noise. They contained just 8.99 and 8.35 unique frames per second. The slot count, memory pools and startup timing all changed, so the cause of the pink noise remains uncertain.

**Class 45 comparison.** `--raw12-video-uhd-class45-probe` runs the same 4K two-slot test with a separate Class 45 block for each 10 MB output. RAW startup stops if either block is unavailable. No other pool supplies video outputs. Use only the SD card with Auto, 4K 30p, 12-bit RAW and Suppress MOV enabled. After a short clip, check whether live view resumes. Keep the RVS, RST and ZRV files. A successful startup snapshot should show two Class 45 allocations. On camera, V023 used two Class 45 blocks and live view resumed normally. Only 27 of 85 timeline positions contained images, about 9.52 fps. This short test does not establish long-term stability or explain the pink noise seen with more slots.

**Early stop on the first clip.** The `nightly` profile and builds with `--raw12-video-startup-probe` log the first 12 write calls in the MXD1 page of the ZRV. Keep both the ZRV and the matching RST. Run `python3 tools/analyze_zrv_source.py Z62Vxxx.ZRV Z62Vxxx.RST` and inspect `stream.startup_writes`. The reported stop time is when the module first observed the inactive movie state. Both SD clips from the two-slot build contained all 12 timing records. On CFexpress, the first 2 MiB write of frame one took 368.742 ms in V032 and 12.519 ms in V033. The native stop trigger remains unknown.

**9 MB comparison without prewriting.** In the V035 camera trial, seven slots and the audio buffer were allocated. The first frame took 35.629 ms to write. All 208 positions contained images and the operator reported no stutter. One short clip cannot establish first-recording reliability. Add `--raw12-video-startup-probe --raw12-video-uhd-9mb-probe` to the release profile. Direct 4K capture requests 9,000,000 payload bytes per output, retaining 2–8 dynamic slots, the audio reserve and startup timing. This build neither creates nor removes `Z62Wxxx.BIN` files. Use only CFexpress at 4K 30p, 12-bit RAW, A or Auto and Suppress MOV On. After a cold start, record two short clips and keep both ZRV/RST pairs. Check the actual slot count in the RST. Hardware enforcement of the output limit remains unverified. Avoid noisy or highly detailed scenes.

**CFexpress first-write comparison.** In V034 the standby probe took 93.880 ms and the first frame took 28.303 ms to write. All 151 positions contained images and the operator reported no stutter. V034 used the earlier build that kept the file. Automatic cleanup awaits camera testing. Add both `--raw12-video-cfb-warmup-probe` and `--raw12-video-startup-probe`. Use only CFexpress with the module in the root of A. Save 4K 30p, 12-bit RAW, A or Auto and Suppress MOV On before restarting. Once per module load, the standby probe checks `Z62W000.BIN` through `Z62W015.BIN` on A and skips files it detects. Reserve these names and avoid concurrent changes. The new probe writes a tagged 4096 B header and 2 MiB of zeros. After a successful close, it checks the size, reads back the tag and index, then attempts to remove only its own file while still in standby. Existing files are kept. Wait at least three seconds after preview stabilizes and until the card light goes out, then record two clips. Starting early can skip the probe or delay capture while a write finishes. Both clips share the same `stream.startup_writes.cfb_warmup` result. Compare its `status` and `payload_ms` with each clip's `chunks[1].write_ms`. A `cleanup` value of `deleted` confirms that the path was absent after deletion. Write or verification failures and early recording may leave a file behind.

**Short 4K recording.** Select 2160p at 24p or 30p. Set `RAW video = 12-bit`, `ZRV card = A (CFB)` and `Suppress MOV = On`. Check the ZRV and RST after recording. For `0x3002`, inspect the startup allocation log.

**4K direct-source capacity and risk.** `--raw12-video-direct-source --raw12-video-uhd-10mb` sets the requested NEF payload limit to 10,000,000 bytes per 3840×2160 output. The allocator keeps two to eight slots and releases them if fewer than two are available. With audio enabled, each additional video allocation from generic pool 1 must leave 3,274,239 bytes for PCM, headroom and allocation overhead. V029–V031 all obtained six slots and an audio buffer on camera. The first clip stopped early after a 397 ms first write. The following two clips recorded normally. The cause of the early stop is still under investigation. Zero or oversized callback lengths cause the frame to be dropped with trace result `0x330b` when tracing is enabled. Hardware enforcement is unverified, and the callback cannot prevent an out-of-bounds write. Short tests cannot establish safe writes in high-noise or highly detailed scenes.

## 1080p60 recording steps

1. Build and install `Z62APP.BIN` using the [release profile](building.md) on this branch. Older packages may lack direct 4K input.
2. In the module menu confirm `RAW video = 12-bit` and `ZRV card = A (CFB)`. Use `Suppress MOV = On` for ZRV-only recording; use `Suppress MOV = Off` to record MOV simultaneously.
3. Enter 1080p60 movie mode and press record; after stopping, ZRV (and MOV in mixed mode) are written to the CFexpress card. The very first recording after installation scans existing ZRV files once and may start ZRV about 2 seconds after MOV; after the sequence is saved, ZRV and MOV start essentially together.
4. Convert or inspect with the converter below or `tools/zrv_to_dng.py`; start with a short clip and check the file and dropped-frame statistics.

## ZRV files and bit depth

ZRV v13 is a continuous RAW container, not DNG or a directly playable video. It retains frame records, timing/write diagnostics, and optional audio and white-balance metadata. The camera menu offers OFF, 12-bit, ZRV card, and Suppress MOV; capture is fixed at 12-bit. The effective-depth header field tells converters which range to use and keeps old experimental files readable.

## Convert with the Rust `zrv_converter`

`zrv_converter/` provides a shared library, the `zrv-converter` CLI, and the `zrv-converter-gui` egui interface, without a Python dependency. It decodes ZRV v13 to uncompressed Bayer DNG sequences, supports 12-bit data, per-frame white balance, WAV export, and dropped-frame compensation. It does not create MOV/MP4, demosaic images, or apply automatic white-balance correction.

### Get and launch the converter

Choose a converter archive from the project's GitHub Release assets for Windows x86_64, macOS Intel x86_64, or macOS Apple Silicon arm64. Archives include CLI, GUI, documentation, and a color profile. On Windows run `zrv-converter-gui.exe`; on macOS run `./zrv-converter-gui` from the extracted directory. Packages are currently unsigned and not notarized.

Alternatively, build from the repository root:

```sh
cd zrv_converter
cargo build --release --features gui --bins
./target/release/zrv-converter-gui
```

Both programs are placed in `zrv_converter/target/release/`, with `.exe` suffixes on Windows. See the [converter README](../zrv_converter/README.en.md) for build and release details.

### Graphical interface

1. Select the input ZRV.
2. Choose a DNG filename prefix, such as `frames.dng` inside a new output directory. Actual files will be named `frames-0001.dng`, etc.
3. Select an output path under “音频 WAV” to export audio. Leaving it unset disables audio export.
4. Under “丢帧处理”, choose the default “复制上一帧” (duplicate previous) or “跳过” (skip). Set an optional color profile, frame limit, and overwrite permission as needed.
5. Click “开始转换” (start conversion). On completion, review missing-frame counts and percentages, inserted and skipped frames, and repeated source payloads before importing the DNG sequence into RAW-capable software.

To inspect a clip without converting, select the input and click “仅分析丢帧 / 重复帧”; no output path is required. The CLI equivalent is `./zrv-converter /path/to/Z62V000.ZRV --probe`. Reports distinguish the whole clip from the converted timeline prefix, ending at the last output ordinal when the frame limit is reached. Repeated data is reported separately from confirmed missing frames. See [analysis fields](../zrv_converter/README.en.md#missing-and-repeated-frame-analysis).

The current GUI labels are Chinese.

### Command line

Run these commands from the extracted directory. In Windows PowerShell replace `./zrv-converter` with `.\zrv-converter.exe`.

```sh
# DNG and audio; missing frames duplicate the previous frame by default
./zrv-converter /path/to/Z62V000.ZRV \
  --output /path/to/output/frames.dng --wav /path/to/output/audio.wav

# Skip missing frames
./zrv-converter /path/to/Z62V000.ZRV \
  --output /path/to/output/frames.dng --dropped-frames skip

# Output at most 100 DNGs, including duplicates
./zrv-converter /path/to/Z62V000.ZRV \
  --output /path/to/output/frames.dng --limit 100

# Audio only
./zrv-converter /path/to/Z62V000.ZRV --wav /path/to/output/audio.wav
```

The default color profile is embedded. Use `--color-profile PATH` for another JSON profile, `--black-level N` to override black level, and `--force` to overwrite existing output. ZRV white-balance gains set each DNG's `AsShotNeutral`; files without white-balance records use profile defaults.

Compensation uses explicit ZRV missing-frame records. `--dropped-frames duplicate-previous` (default) copies the latest valid frame's pixels and white balance, including consecutive and trailing gaps; it does not interpolate motion. Leading gaps have no previous frame and are skipped. A stream without valid frames produces no DNGs. `skip` omits missing frames and retains gaps in filename ordinals. The CLI JSON report includes output count, duplicate count, leading missing frames, and file hashes.

WAV always uses the complete recording timeline and is not shortened by `--limit` or skip mode. Playing skipped frames as a gapless sequence shortens video duration; leading missing frames also require audio alignment using original ordinals. Convert a small sample to inspect color and depth before exporting everything.

## Convert with `zrv_to_dng.py`

`tools/zrv_to_dng.py` parses and decodes ZRV v13 into uncompressed DNGs, each containing a Bayer RAW image. It does not encode MOV, denoise, demosaic, render colors, or apply automatic white-balance correction. Continue processing in RAW/DNG-capable software.

Run the Python reference implementation from the repository root:

```sh
python3 tools/zrv_to_dng.py /path/to/Z62V000.ZRV --output /path/to/frames.dng
```

Outputs are named `frames-0001.dng`, `frames-0002.dng`, etc. The output argument specifies a filename prefix. Create a separate directory with sufficient space and avoid name conflicts. `--limit N` converts only the first N valid frames for sampling; `--force` allows overwriting existing DNGs.

The converter reads `tools/z62_liveview_color_profile.json` by default and reports the input hash, frame ordinals, depth, profile, and output hashes. `--color-profile PATH` selects another compatible profile, while `--black-level N` overrides black level in output code values. 12-bit output uses the corresponding 12-bit range; compatibility handling for old experimental 10-bit files remains in the converter. With no ZRV white-balance record, profile defaults apply. Initial and per-frame white-balance records map to each DNG's `AsShotNeutral`. These are RAW metadata; final color still depends on the decoder and profile.

Options:

```text
--output PATH          DNG filename prefix and output location
--wav PATH             Export embedded stereo PCM audio to WAV
--color-profile PATH   DNG profile JSON; defaults to tools/z62_liveview_color_profile.json
--black-level N        Override output DNG black level
--limit N              Limit valid frames; 0 means unlimited
--force                Allow overwriting output files
```

For WAV-only export, omit `--output`. For both outputs, supply both options. WAV uses the same container parser and fills missing audio samples with silence. A ZRV without complete PCM payload causes an error.

The script rejects non-v13 files, damaged records, unknown depths, and frames exceeding the declared white level. If conversion stops, inspect the error and generated frames; do not treat partial output as complete. If colors are wrong, verify the profile matches the camera/RAW path and inspect CFA, black level, white level, and `AsShotNeutral` in your RAW software. The converter cannot ensure identical rendering across applications.

## WAV example

```sh
python3 tools/zrv_to_dng.py /path/to/Z62V000.ZRV \
  --output /tmp/zrv-frames.dng \
  --wav /tmp/Z62V000.wav
```

## RST diagnostics

**Direct UHD checks, current build pending camera testing.** Pre-submit checks are unchanged. A callback with code `0x42192C02` and a length from 1 through the output capacity can queue a frame even when the source hash changes. The trace marks such frames with `0x330C` when available. The same decision applies without a trace. Invalid lengths and unexpected callback codes drop the frame with `0x330B` and `0x330D`, respectively. The optional `--raw12-video-tear-probe` adds nine-region sampling at 3840×2160. Frames may tear or fail to decode. Use only for testing. Pan across vertical edges for 10–12 seconds to stay within the 512-record trace.

Analyze the paired ZRV and RST below and inspect the top-level `review_ordinals`. Compare each listed frame with its immediate neighbors. ZRV ordinals start at 1. Subtract 1 for a zero-based timeline that preserves gaps. The `direct_check.changed_blocks` entries report changed byte counts and first and last differences across nine sampled blocks. Rows and RAW byte offsets within each cropped row start at zero. The two extra columns are diagnostic only. A marker or sample change alone cannot establish tearing.

In direct-source mode, `direct_source.source_changes` lists source sample changes detected after submission. The experimental trace also reports changed sample rows at 25%, 50% and 75% of image height in `check.changed_rows_pct`. The `notifications_to_check` field counts notification advances up to the callback check. Older traces lack these details. Sample changes cannot establish which pixels the NEF encoder read.

If recording also produced an RST trace, analyze it alone or with its ZRV:

```sh
python3 tools/analyze_zrv_source.py /path/to/Z62V000.RST
python3 tools/analyze_zrv_source.py /path/to/Z62V000.ZRV /path/to/Z62V000.RST
```

RST diagnoses acquisition and writing; it is not conversion input, and normal ZRV-to-DNG conversion does not require it. Write benchmarks and recording queue traces generate diagnostic data. Read the relevant build and on-camera test instructions before enabling them.
