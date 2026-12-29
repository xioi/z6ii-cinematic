**中文** | [English](#english) | [返回首页](../README.md)

# 实时亮度波形图

适用于 Nikon Z 6II C 1.70 的后屏横向取景。照片模式、视频待机和录像中都可以查看波形。波形占用原厂直方图的位置，切换显示方式不会增加 DISP 页面。照片和视频的显示方式分别保存在照片拍摄菜单和视频拍摄菜单中，互不影响。

## 开启和恢复

1. 安装[全功能模块](../README.md#第三步安装全功能模块)。已安装相同加载器的相机只需更新卡根目录的 `Z62APP.BIN`。
2. 照片模式打开 **MENU → 照片拍摄菜单 → Histogram display**，进入二级菜单选择 **HIST**、**WAVE** 或 **RGB** 并按 **OK**；视频模式打开 **MENU → 视频拍摄菜单 → Histogram display**，选择 **HIST**、**WAVE**、**RGB**、**RAW LIN(REC)** 或 **RAW LOG(REC)** 并按 **OK**。一级行会显示当前值，其中两种 RAW 模式分别简写为 `LIN` 和 `LOG`，避免占用过多行宽。
3. 返回拍摄画面，按 **DISP** 切到原厂直方图所在的页面。照片与视频的设置分开记录，切换模式不会覆盖另一种模式的选项。

视频菜单的 **RAW LIN(REC)** 和 **RAW LOG(REC)** 会在 RAW 视频录制期间从 RAW 12bit 源采样波形，只反映录像裁剪区域内的原始 Bayer 码值，不受白平衡和优化校准影响。RAW LIN 保留线性码值显示：0–4095，黑电平约 252、白电平 4095，252–4095 映射到面板底部到顶部，适合判断精确削波。RAW LOG 使用 4EV 对数显示区间：256 及以下归到底部，512、1024、2048 分别约在 25%、50%、75% 高度，4095 到顶；ISO 每提高一档，理想情况下整体上移约 24 个亮度级，便于观察暗部分布。由于视频待机预览不是 RAW 12bit 源，未录制或未启用 RAW 视频时这两个选项会临时回退到实时取景亮度波形，开始 RAW 录制后自动切换到对应的 RAW 12bit 波形。RAW 采样使用 96 个水平采样列，每列 64 个垂直采样点，再插值到面板的 192 列；采样期间允许预览环在安全窗口内前进，避免 60fps 下因帧号变化反复丢弃波形。

面板目前固定为原厂直方图位置的小尺寸（`200×101`），不支持轻触缩放或切换尺寸；`Z62MOD.CFG` 中旧的尺寸记录会被忽略，面板内轻触不会拦截触控，仍走原厂触控逻辑。

要恢复原厂直方图，在对应模式的菜单选择 **HIST**。如果只想暂时隐藏波形，按 **DISP** 切到其他页面即可。

## 怎么读波形

- **左右位置**对应取景画面的左右位置。画面右侧的亮窗会在波形右侧留下亮度较高的轨迹。
- **上下高度**表示亮度。暗部靠下，高光靠上。水平参考线将亮度范围大致分成四段。
- **轨迹的明暗**表示采样密度。同一列中，落在相近亮度的采样点越多，轨迹越亮。
- **RGB 模式**把实时取景 YUV 转换为 R/G/B 后叠加显示：单独通道以红/绿/蓝绘制，重叠处按加色关系显示为黄/青/品红/白。它反映的是经过白平衡、优化校准和显示映射后的画面颜色，不是 RAW 传感器数值。

例如，拍摄一面左暗右亮的墙，波形会左低右高。把亮区移到画面中央，较高的轨迹也会跟着移到中央。若同一列里既有天空又有阴影，波形会在该列上下同时出现。

## 使用范围与排查

亮度波形取自实时取景的亮度信号。面板固定为 `200×101`（内部网格 `192×96`），每个格子就是屏幕上的 1 像素；亮度级数为 `96` 级（Y 和 RGB 各通道均为 0–255，255 对应面板顶部，范围外的值归到两端），不再固定为 32 级。RGB 使用全范围 BT.601 系数从实时取景 YUV 转换。采样目标约为每秒 10 次；亮度波形按 192 个采样列覆盖画面宽度，每列垂直采样 64 个点；RGB 波形使用 96 个采样列，每列采样 64 个点。绘制时展开到面板的 192 个 1px 像素列，并补齐相邻亮度级之间的短空隙；绘制直接写 UI 图层，使用纵向 6-1-1 密度滤波、水平仅在采样列边界做 1px 过渡以及 alpha 混合，降低锯齿同时避免整体发糊。轨迹贴顶时可尝试降低曝光，观察高光细节是否恢复。亮度波形本身无法判断 RAW 文件是否已经过曝或单个颜色通道是否溢出；需要 RAW 码值时请使用视频模式的 RAW 选项并开始 RAW 视频录制。

如果选择 **WAVE** 后仍看到原厂直方图，请先确认使用后屏横向取景，并已切到直方图页。切换拍摄模式后，模块会等待新样本。超过约 400 毫秒没有有效样本时，面板区域会暂时清为透明（不再回退显示原厂直方图柱条），取得新样本后自动恢复；在菜单中切回 **HIST** 会立即恢复原厂直方图。当前版本未适配 EVF 波形显示。

自行构建时请启用 `--waveform` 并保留默认配置菜单，详见[构建说明](building.md)。

---

# English

[中文](#实时亮度波形图) | **English** | [Back to home](../README.en.md)

# Live luminance waveform

On a Nikon Z 6II running C 1.70, the waveform replaces the histogram on the existing DISP page. It works on the rear LCD in landscape orientation for photos, movie standby, and recording. Photo and movie display modes are stored separately in the photo shooting menu and the movie shooting menu.

## Enable or restore

1. Install the [full module](../README.en.md#step-3-install-the-full-feature-module). If the same loader is already installed, only update `Z62APP.BIN` in the card root.
2. In photo mode open **MENU → Photo shooting menu → Histogram display** and choose **HIST**, **WAVE**, or **RGB**, then press **OK**. In movie mode open **MENU → Movie shooting menu → Histogram display** and choose **HIST**, **WAVE**, **RGB**, **RAW LIN(REC)**, or **RAW LOG(REC)**, then press **OK**. The root row shows the current value, abbreviated to `LIN` or `LOG` for the two RAW modes to keep the row compact.
3. Return to live view and press **DISP** until you reach the histogram page. Photo and movie settings are stored separately, so switching modes does not overwrite the other mode's selection.

**RAW LIN(REC)** and **RAW LOG(REC)** in the movie menu sample the RAW 12-bit source while RAW video is recording, showing raw Bayer values inside the recorded crop without white balance or Picture Control. RAW LIN keeps the linear 0–4095 scale: black is around 252, white is 4095, and 252–4095 maps from bottom to top for precise clipping checks. RAW LOG uses a 4EV display range: values at or below 256 clamp to the bottom, 512/1024/2048 sit near 25%/50%/75%, and 4095 reaches the top. Each one-stop ISO increase ideally shifts the plot upward by about 24 levels, making shadow detail easier to inspect. Because video standby does not expose the RAW 12-bit source, both options temporarily fall back to live-view luminance while idle or when RAW video is disabled, then switch to the selected RAW 12-bit view once recording starts. RAW sampling uses 96 horizontal columns with 64 vertical samples per column, interpolated onto the panel's 192 columns. The sampler accepts preview-ring advances within the validated safe window so 60 fps frame counter changes do not repeatedly discard the waveform.

The panel is fixed to the small native histogram size (`200×101`); tap-to-zoom and size switching are disabled. Any old size value in `Z62MOD.CFG` is ignored, and tapping inside the panel no longer intercepts touch input.

Select **HIST** in the corresponding menu to restore the Nikon histogram. To hide the waveform temporarily, press **DISP** to switch pages.

## Read the display

- **Horizontal position** follows the image from left to right. A bright window on the right produces a high trace on the right.
- **Height** represents luminance. Shadows sit near the bottom and highlights near the top. Horizontal guides divide the range into roughly four equal parts.
- **Trace intensity** indicates sample density. A brighter trace means more samples in that column share a similar luminance.
- **RGB mode** converts live-view YUV to R/G/B and overlays the channels: individual channels draw red/green/blue and overlaps use additive colors (yellow/cyan/magenta/white). This reflects the displayed image after white balance, Picture Control, and display mapping, not RAW sensor values.

Aim at a wall with a dark left side and a bright right side. The trace should be low on the left and high on the right. Pan until the bright area reaches the center and the high trace should follow. A column containing both sky and shadow can produce two separate traces.

## Scope and troubleshooting

The panel is fixed to `200×101` (internal grid `192×96`), with each cell equal to one screen pixel. Brightness resolution is therefore `96` levels (Y and all RGB channels span 0–255, with 255 at the top; out-of-range values clamp to the endpoints) instead of a fixed 32 levels. RGB uses full-range BT.601 coefficients to convert the live-view YUV signal. The target sampling rate is about 10 Hz. The luminance waveform uses 192 sample columns, with 64 vertical samples per column; RGB uses 96 sample columns with 64 vertical samples per column. Drawing expands the samples onto the 192 one-pixel columns of the panel and closes short gaps between adjacent brightness levels. Pixels are written directly to the UI layer using vertical 6-1-1 density filtering, one-pixel horizontal transitions only at sample-column boundaries, and alpha blending to reduce aliasing without making the whole trace blurry. If the trace touches the top, try reducing exposure and check whether highlight detail returns. The luminance waveform alone cannot establish whether the RAW file or an individual color channel has clipped. For RAW code values, select RAW in the movie menu and start RAW video recording.

If **WAVE** still shows the Nikon histogram, check that you are using the rear LCD in landscape orientation on the histogram page. The module waits for a fresh sample after a mode change. If no valid sample arrives for about 400 ms, the panel area is temporarily cleared to transparent (the Nikon histogram bars are not drawn back) and returns once fresh samples resume. Selecting **HIST** in the menu restores the Nikon histogram immediately. EVF waveform display is currently unsupported.

For custom builds, enable `--waveform` and keep the default configuration menu. See the [build guide](building.md) in Chinese.
