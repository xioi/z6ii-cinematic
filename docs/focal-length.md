**中文** | [English](#english) | [返回首页](../README.md)

# 焦距显示

适用于 Nikon Z6II C 1.70。打开 **设定菜单 → Focal length → On**，用可通信的变焦镜头转动变焦环。照片取景、视频待机和录制时，原厂页面允许显示焦距的位置会出现 `35mm` 或 `24.5mm` 等读数。开关默认关闭，保存失败会保留原设置。

- 若没有读数，先检查菜单开关、镜头通信和 DISP 页面。电动变焦沿用原厂显示。
- 同一连接类型暂时返回零时，保留上一次有效读数。部分转接环无法报告断开，可能留下旧读数。
- 两个原厂回调都就绪后才显示扩展读数。选择 Off 可停止扩展显示，已安装的回调会交还原厂处理，重启后才卸载。

Nightly 包含此功能。要复现 V7 真机测试版，在仓库根目录执行以下命令。默认 Release 不含此功能。

```sh
python3 z62_extensions/tools/build.py --profile release --focal-length --output artifacts/focal-v7/Z62APP.BIN
```

测试者反馈 V7 真机测试通过，未逐项报告镜头型号、闪烁、取景器与休眠唤醒结果。夜间构建包含其他实验功能，需单独验证。详见[构建说明](building.md)和[验证记录](research-notes.md#focal-v7)。

# English

[中文](#焦距显示) | **English** | [Back to home](../README.md)

On the Nikon Z6II running C 1.70, select **Setup menu → Focal length → On** and turn the zoom ring on an electronically coupled lens. The stock focal length field shows readings such as `35mm` or `24.5mm` in photo live view, movie standby and recording when the display page permits it. The setting defaults to Off. A failed save keeps the previous setting.

- If no reading appears, check the setting, lens connection and DISP page. Power zoom uses the stock display.
- A transient zero keeps the last valid reading for the same connection type. Adapters that fail to report disconnection may leave stale values.
- Both callbacks must be ready. Off returns control to the native display. Installed callbacks remain until restart.

Nightly includes this feature. To reproduce the V7 camera test build, run the command above with `--profile release --focal-length`. The default release omits this feature. The tester reported a successful camera test without separate results for lens model, flicker, EVF or wake from standby. Nightly requires separate validation. See [building](building.md) and [test notes](research-notes.md#focal-v7).
