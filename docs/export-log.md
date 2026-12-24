**中文** | [English](#english) | [返回首页](../README.md)

# 导出日志

适用于 Z6II C 1.70 和兼容加载器。实验性 SD 模块，新增功能尚未真机验证。导出日志不修改配置，开机时不会自动写日志。

1. 在开机后复现问题，停止录像，等待写卡结束。若仍可操作，请在关机前导出。
2. 进入「设定菜单 → 导出日志」，按 OK 或右键。等右侧的 `...` 变为结果，期间保持卡在机内。
3. 例如 `B:001` 表示 SD 卡根目录的 `Z62DG001.LOG`，`A:002` 表示 CFexpress/XQD 卡根目录的 `Z62DG002.LOG`。日志末尾应有 `[end]`。分享前请检查内容。

| 显示 | 含义及处理 |
|---|---|
| REC | 正在录像或 RAW 尚未收尾，稍后重试 |
| CARD | 未找到可读取的 Z62APP.BIN，检查卡 |
| STAT | 文件状态查询异常，已停止创建文件 |
| FULL | 000 至 999 编号均已占用，请备份后整理日志 |
| ERR | 创建、写入或关闭失败，检查剩余空间与写保护，可能留下不完整文件 |
| SIZE | 诊断数据超过缓冲区，未写入 |

现有 ABI 只提供版本、大小和目标机型。按宿主顺序先检查 B 再检查 A，以导出时能打开的第一份模块所在卡为目标。换卡或双卡均有模块时，可能与启动时使用的卡不同。仅在目标文件返回不存在时创建，不主动删除日志。每次请求最多检查 1000 个编号。

日志为当前开机周期的文本快照，包含模块标识、宿主 ABI、启动耗时、配置状态、显示开关、焦距和电量采样，以及编入的录像与 RAW 统计。配置卡字段 65/66 分别表示 A/B，0 表示未确定。对焦字段统计竖拍绘制路径中符合颜色筛选的候选矩形，不能用作合焦次数。无采样或路径未启用时部分数值为零。没有接入双处理器异常附件或跨重启崩溃恢复。未采集照片、卡内文件清单或内存转储。

构建时添加 `--export-log --menu-locale`。单独使用 `--export-log` 显示英文。详见[本地化](menu-localization.md)、[测试记录](research-notes.md#export-log-c170)及[字形许可](menu-font-license.txt)。

# English

[中文](#导出日志) | **English** | [Back to home](../README.en.md)

Experimental Z6II C 1.70 SD module for a compatible loader. Hardware validation is pending. After recording and card writes stop, choose Setup Menu → Export log and press OK before powering down. Wait for the status to change. B:001 refers to Z62DG001.LOG at the SD card root. A denotes the CFexpress/XQD card. A complete report ends with [end]. Review before sharing.

REC means busy, CARD means no readable module, STAT means a file query failed, FULL means all 1000 numbers are taken, ERR means file creation, writing or closing failed, and SIZE means the buffer was exhausted. The module searches B then A for Z62APP.BIN at export time. Card swaps or duplicate modules can change the destination.

The current-session report covers boot timing, configuration, display, focus-color candidates and movie counters. No crash attachments or persistent crash history. Build with `--export-log --menu-locale` for localized labels or `--export-log` for English.
