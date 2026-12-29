# SDK 文件与资源约定

本目录只放跨功能复用的模块基础设施。单个功能的业务逻辑、hook 包装和功能头文件放在 `../plugins/`，与对应 `.c` 同目录；构建时同时使用 `-I sdk` 和 `-I plugins`。

## 文件用途

| 文件 | 用途 | 修改注意 |
| --- | --- | --- |
| `resource_ids.h` | 统一资源 ID 表：动态菜单文本槽位、原生文本 ID、row id、配置键、hook 点和菜单 patch 目标 | **自动生成，不要手改**。修改 `../tools/feature_table.py` 后运行 `python3 z62_extensions/tools/feature_table.py --write` |
| `config_schema.h` | 持久化配置的默认值、类型/范围校验和 `z62_cfg_get_*` / `z62_cfg_set_*` 访问器 | **自动生成，不要手改**。配置项在 `../tools/feature_table.py` 的 `CONFIG_KEYS` 表中声明，修改后运行 `--write` |
| `plugin.h` | 统一插件入口宏：`Z62_PLUGIN_READY(name)` / `Z62_PLUGIN_INSTALL(name)` | 插件入口必须使用该约定；新增插件需在 `feature_table.py` 的 `PLUGIN_FILES` / `PLUGIN_ENTRIES` 登记 |
| `z62.h` | Z6II 模块 ABI、`Z62_TARGET` 和 `z62_main()` 声明 | 修改 ABI 前确认加载器兼容 |
| `module.ld` | 模块链接脚本和 BSS/镜像边界 | 改布局会影响模块加载和重定位 |
| `user_config.h` | `Z62MOD.CFG` 持久化配置读写；512 槽位记录、校验和旧格式迁移 | 新配置键必须由 `feature_table.py` 的资源表分配，不在代码里写魔法数字 |
| `config.h` | 共享配置结构和默认值：显示信息、画质/对焦/声音/回放筛选、Wi-Fi 地区等配置项 | 新增持久化字段时同步检查 `user_config.h` 和默认值迁移 |
| `wifi_regions.h` | Wi-Fi 地区与 80 MHz 配置常量 | 数值持久化在配置中，只追加不重排 |
| `playback_filter_config.h` | 回放筛选条件解析与校验 | 与 `config.h` 的回放筛选字段保持一致 |
| `menu.h` | 设定菜单根行注入、动态文本标签、widget 值更新、`z62_menu_prepare_rows()` / `z62_menu_publish_rows()` | 新增设定根行要同步更新 `Z62_MENU_EXTRA_ROWS` |
| `native_menu.h` | 原生二级菜单页构造、行事件复制、返回回调绑定和页面显示 | 行文本 ID、row id、目标页面 ID 必须来自资源表 |
| `custom_menu.h` | 自定义菜单页面状态机与动作回调接口 | 页面项必须提供唯一的 child 或 action |
| `menu_locale.h` | 旧的原厂菜单本地化文本 ID 和扩展文本枚举（根地址与当前 C1.70 不匹配，旧路径回退 ASCII） | 新增功能文本优先使用资源表分配的动态槽位或 `menu_labels.def` 词表 |
| `menu_golden_font.h` | 菜单字体、字形组合与自定义 locale 文本绘制支持 | 修改字形数据结构前核对 QEMU/真机字体渲染 |
| `menu_battery_glyphs.h` | 菜单电池百分比标签的 CJK 字形子集 | 由 `tools/make_horizon_glyphs.py --battery` 生成，不手改字形数据 |
| `menu_region_glyphs.h` | 地区标签缺失的 CJK 字形轮廓 | 由 `tools/make_horizon_glyphs.py` 生成，不手改字形数据 |
| `menu_labels.def` | 统一菜单词表：编号、键、英文/简体/繁体三组 UTF-16 文本，按功能条件编译 | 由 `tests/test_menu_locale.py` 检查编号、唯一性、长度和相邻选项顺序；新增菜单文本先在此登记 |
| `feature_labels.h` | 本地化文本表安装（`z62_labels_install()`）、行本地化 `z62_localize_row()` 和 8 行动态文本预留 API | 仅在 `Z62_WITH_MENU_LOCALE` 下编译；入口在 `../plugins/menu_locale.c`；改动后核对文本表与字体根地址 |
| `code_copy.h` | 通用代码区哈希与复制辅助 | 修改前确认所有调用点的缓存维护要求 |
| `slave.h` | Z62S 副核模块 ABI 与入口声明 | 修改前确认加载器协议兼容 |
| `slave_peer.h` | 双 EXPEED 6 主从共享窗口、peer 头部和 cache 维护辅助 | 修改前确认 host 侧协议一致 |

## 功能头文件

功能相关头文件与插件实现放在 `z62_extensions/plugins/`，例如：

- `raw12_*.h`、`movie_*.h`、`exposure_index.h`、`timecode.h`、`opengate*.h`：录像与 RAW 管线；
- `grid_*.h`、`info_page.h`、`info_bitmap.h`、`loaded_indicator.h`、`module_config.h`：UI 与菜单功能；
- `*_bench.h`、`*_probe.h`、`nef_dump.h`、`menu_*_diag.h`：诊断与基准功能。

功能内部私有头文件直接放在对应 `.c` 同目录，不要放回 `sdk/`；只有被多个独立功能共同依赖的 ABI、配置、菜单框架或通用工具才放进 `sdk/`。

## 资源 ID 规则

所有共享资源、配置 schema 和插件组合由 `z62_extensions/tools/feature_table.py` 统一维护，并生成 `resource_ids.h`、`config_schema.h` 与 `../plugins/plugins.generated.h`。新增配置项或资源时：

1. 在 `feature_table.py` 对应表中登记名称、数值、owner、默认值、类型和合法范围（配置项使用 `CONFIG_KEYS`）；
2. 运行 `python3 z62_extensions/tools/feature_table.py --write`；
3. 在 C 代码中使用生成的 `Z62_*` 宏和 `z62_cfg_get_*` / `z62_cfg_set_*` 访问器，不要直接写数字或散落默认值；
4. 运行 `python3 -m unittest discover -s tests -p 'test_*.py' -q`，由 `tests/test_feature_table.py` 检查唯一性、范围和头文件同步。

资源表包含以下类别：

- **动态菜单文本槽位**（`Z62_TEXT_SLOT_*`）：C1.70 可用槽位范围 0–299；grid 预留 250–254，setup 根行预留 255–259。编入焦距显示时第六行预留 260，RAW 的 Off 改用共享槽 297。未编入时 RAW 的 Off 仍用 260。其余文本项使用 261–299。
- **原生文本 ID**（`Z62_NATIVE_TEXT_*`）：普通构建的 INFO 页使用 `0x9e5..0x9eb`，RAW LOG 使用 `0x9ec`；这些文本通过 `info_page.h` 的独立 locale 扩展表追加，不占用或修改 0–299 动态槽位。`--menu-locale` 构建改由 `feature_labels.h` 统一安装词表，RAW LOG 使用 `menu_labels.def` 的 `Z62_LABEL_RAW_LOG`，不再安装独立扩展表。新增自定义文本时同步扩展对应表及其 offsets/attrs，不要越界写动态槽。
- **Row ID**（`Z62_ROW_ID_*`）：setup 根行、grid 行、各功能二级页行；setup 根行从 `0x2ff0` 起，grid 从 `0x2ff8` 起。
- **配置键**（`Z62_CFG_KEY_*`）：`0x5a620000..0x5a62001d` 的 profile/界面配置区、`0x5a620100..` 的功能配置区，以及已有 legacy 键。
- **Hook 点**（`Z62_HOOK_*`）：原厂函数指针槽、菜单头和页面对象；多个功能共享的链（如 `Z62_HOOK_LIVE_UPDATE`、`Z62_HOOK_TOUCH`、`Z62_HOOK_MOVIE_RECORD`）必须在 owner/注释中标明。

## 当前功能

已从主仓库迁移全部功能与 SDK，包括竖屏 UI、录像时长扩展、视频方向、12bit RAW 视频（含时间码扩展）、OpenGate、波形图、EI、画幅辅助线、电量百分比、取景网格、INFO 页及相关诊断/加载器工具。

- 功能代码与功能头文件：`../plugins/*.c`、`../plugins/*.h`
- 菜单配置：`../plugins/module_config.h`
- 菜单本地化插件入口：`../plugins/menu_locale.c`（`--menu-locale`，词表与动态预留见 `feature_labels.h` / `menu_labels.def`）
- 插件组合与初始化顺序：`../plugins/plugins.generated.h`（由 `feature_table.py` 的 `PLUGIN_FILES` / `PLUGIN_ENTRIES` 生成）
- 共享资源 ID：`resource_ids.h`（由 `feature_table.py` 统一生成）

## 构建与验证

```sh
python3 z62_extensions/tools/build.py --profile release \
  --output artifacts/release/Z62APP.BIN --force
python3 z62_extensions/tools/feature_table.py --check
python3 -m unittest discover -s tests -p 'test_*.py' -q
```

完整 profile/CI 说明见 [../../docs/building.md](../../docs/building.md)。

构建成功不等于真机验证；菜单显示、叠加层坐标、`LIVE_UPDATE` 时序和画幅切换仍需要 QEMU/真机确认。
