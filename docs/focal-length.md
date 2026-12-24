**中文** | [English](#english) | [返回首页](../README.md)

# 焦距显示

Z6II C 1.70。用户反馈焦距显示已通过真机测试，未提供具体构建哈希或逐场景记录。使用原厂焦距文字位置，在照片取景、视频待机和录制时显示镜头报告的毫米数，例如 `35mm`、`24.5mm`。原厂显示页面决定控件是否可见。电动变焦由原厂接管，模块不改动 W/T 条。

## 使用与检查

1. 已安装兼容加载器时，先备份卡上的 `Z62APP.BIN` 和 `Z62MOD.CFG`。待写卡结束，关机取出电池，再更换卡上模块。此文件不能作为固件升级包使用。
2. 在「设定菜单 → Focal length → On」开启，默认 Off。保存失败时保留原值。重启后检查配置。
3. 接入可通信的变焦镜头，转动变焦环并核对读数。检查 DISP、半按快门、后屏与取景器切换、横竖屏、回放、录像启停。关闭功能或检测到镜头断开后，补充文字应清除。
4. 无显示时检查镜头通信和 DISP 页面。部分转接环只在变焦时上报，同一连接类型短暂返回零时保留上次读数。若转接环不报告断开，可能残留旧值。显示异常时关闭功能，必要时断电换回备份。

模拟读数测试中，停录后一次采样显示控件已隐藏。请重点检查停录后焦距能否恢复、有无闪动。

## 构建

在项目根目录运行 `python3 z62_extensions/tools/build.py --focal-length --output artifacts/focal-lcd/Z62APP.BIN`。可与 `--battery-percent` 组合。参见[构建说明](building.md)和[研究笔记](research-notes.md)。

# English

[中文](#焦距显示) | **English** | [Back to home](../README.en.md)

The user reported a successful test on a Z6II running C 1.70. The exact build hash and individual scenarios were not recorded. The native widget shows lens-reported focal length in photo live view, movie standby and recording, for example `35mm` or `24.5mm`. The stock page controls visibility. Firmware retains control of power zoom and the W/T bar.

## Use and checks

1. With a compatible loader installed, back up `Z62APP.BIN` and `Z62MOD.CFG`. Wait for writes to finish, turn the camera off and remove the battery before replacing the card module. Never use it as a firmware update.
2. Select Setup menu → Focal length → On. The default is Off. A failed save keeps the previous setting. Check persistence after restarting.
3. Zoom a communicating lens and compare readings. Check DISP, half-press, LCD and EVF switching, rotation, playback and recording transitions. Disabling the feature or detecting disconnection should clear the added text.
4. If missing, check communication and the DISP page. A zero sample preserves the last reading for the same connection type to support intermittent adapters. An unreported disconnect may leave stale text. Disable the feature or power down and restore the backup if needed.

One simulated sample showed a hidden widget after recording stopped. Check for recovery and flicker on the camera.

## Build

Run `python3 z62_extensions/tools/build.py --focal-length --output artifacts/focal-lcd/Z62APP.BIN` at the project root. Compatible with `--battery-percent`. See [build options](building.md) and [research notes](research-notes.md).
