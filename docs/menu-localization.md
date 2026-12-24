**中文** | [English](#english) | [返回首页](../README.md)

# 统一菜单本地化

Z6II C 1.70 实验功能，默认关闭。用户已反馈带 EI 修复的首版本地化组合真机通过，新增导出日志版待测。编译时添加 `--menu-locale`。在机身设定菜单切换语言，简体中文和繁体中文使用对应译文，其余语言使用英文。没有额外语言开关。启动时若文字表或所需字体表不匹配，保留原英文菜单。

- 设定菜单支持电量百分比、焦距、RAW 视频、曝光指数、直方图、画幅辅助线和[导出日志](export-log.md)。按编译选项显示。开关、RAW 卡槽选择与停用 MOV 状态按语言显示。HIST、WAVE、卡槽代号、数值和画幅比例沿用原标记。
- 取景网格沿用原厂标题，翻译关闭和黄金分割。未改写系统全局翻译、加载标记或模块就绪提示。
- [词表](../z62_extensions/sdk/menu_labels.def)按移植清单收录 54 个功能标题。00 表示共用选项或机型专用文字。未接入的功能仅预留标题，功能移植时补齐子菜单和提示。将对应行从资源清单区移到实际菜单的条件编译块，用符号引用词条，勿将随构建改变的编号写入配置。常规构建不定义 Z62_CATALOG_ALL。
- 测试前备份卡上模块和配置。先检查简繁英、其他语言回退、缺字、切换后重进菜单、开关保存与重启。若异常，等待写卡完成并关机后恢复原模块。仅适用于已有兼容加载器的测试机，不能用作固件更新。

```sh
python3 z62_extensions/tools/build.py --grid --battery-percent --focal-length --menu-locale --output artifacts/locale/ui/Z62APP.BIN
python3 tests/check_menu_locale.py
```

模拟器组合在上述参数增加 `--grid-qemu-test`，输出到 `artifacts/locale/combo/Z62APP.BIN`。按[工具说明](TOOLS.md)生成 RAM 镜像，仅在测试镜像把清单中的 z62_user_config_state 预置为 2。加载地址 0xd1000000，采集该地址起的完整模块内存 loaded.bin 及 0xc1d60b58 起 40 字节 roots.bin 到 artifacts/locale。运行 `python3 tests/check_menu_locale_qemu.py artifacts/locale <eg1850_mas_01700路径>`。详见[研究记录](research-notes.md#locale-c170)。

# English

[中文](#统一菜单本地化) | **English** | [Back to home](../README.en.md)

Experimental Z6II C 1.70 support, disabled by default. The user reported a successful hardware test of the initial localized build with the EI fix. The log export build is pending hardware tests. Add `--menu-locale` to the build. Select Simplified Chinese or Traditional Chinese in camera settings. Other languages use English. Unexpected stock table pointers leave the English fallback intact.

The build selects only active setup labels for battery, focal length, RAW recording, exposure index, histogram and framing guides, plus grid choices and optional log export. Switches and RAW card and MOV status are localized. Numeric formats, HIST, WAVE, slot codes and diagnostic indicators stay unchanged. The 54 catalog titles include future features. Add their options and prompts when wiring each menu.

Use the build and checks above. Back up the module and settings on a test camera with a compatible loader. Check glyphs, switching, persistence and reboot. Restore the backup if necessary. This is an SD module only.
