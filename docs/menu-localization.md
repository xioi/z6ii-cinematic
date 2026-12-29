**中文** | [English](#english) | [返回首页](../README.md)

# 统一菜单本地化

Z6II C 1.70 实验功能，`release` profile 默认启用；其它构建需显式添加 `--menu-locale`。模块启动时把模块自有菜单行从动态 ASCII 标签切换为原厂文本表 ID，简体中文和繁体中文使用词表译文，其他语言回退英文。没有额外的语言开关，跟随机身设定菜单的语言。若运行期文本表根地址或所需字体表不匹配，保留原有英文 ASCII 菜单。

## 行为与范围

- 启动时由插件 `plugins/menu_locale.c`（入口 `z62_plugin_menu_locale_install`）安装词表：保留原厂 ROM 文本基址，只把样式表、偏移表和属性表替换为模块 BSS 中的扩展表（原厂 0x9e4 项保持不变，新 ID 从 `0x9e5` 起）。
- 词表由 `z62_extensions/sdk/menu_labels.def` 声明，每行一个 `LABEL(编号,键,"英文","简体","繁体")`；三组 UTF-16 文本连续打包，36 种语言共用这三组（语言 8 为简体、9 为繁体，其余用英文）。
- 已接入的行：设定根行的 `RAW video recording`、`Exposure index`、`Framing guide`、`Battery percent`、`Focal length`；RAW 子页的 `Off`、`ZRV card: Auto/A (CFB)/B (SD)`、`Suppress MOV: Off/On`；ZRV 卡子页的 `Auto`；停用 MOV 子页的 `Off`/`On`；EI 子页的 `Off`；画幅辅助线子页的 `Off`；照片和视频拍摄菜单注入的 `Histogram display` 行标签；视频波形子页的 `RAW LOG(REC)`；取景网格页、电量和焦距开关的 `Off`/`On` 与取景网格的 `Golden ratio`。
- 保持不变的标签：根行 `hacked by imjiong` 及其 `INFO` 值、各行的值文本（`12-bit`、`HIST`/`WAVE`/`RGB`/`LIN`/`LOG`、`EI 100`–`EI 400`、各画幅比例、ZRV 卡和停用 MOV 的英文行仍是值的原始写法）、波形子页的 `RAW LIN(REC)`、取景网格的 `4x4`/`3x3`（`--grid-2x2` 时含 `2x2`）。INFO 信息页的 7 行正文在本地化构建里改为引用词表里的 `INFO_*` 词条（英文文案与之前一致，中文两行仍由内嵌位图绘制）。
- 词表按功能条件编译：常规构建不定义 `Z62_CATALOG_ALL`，未接入的功能标题只占编号、不进入二进制。`tests/check_menu_locale.py` 会用每次构建的真实宏集合预处理词表，核对选中的三种语言文本都在镜像里、未选中的词条都不在镜像里。

## 动态文本预留

`z62_labels_set_dynamic(row, en, cn, tw)` 保留 8 个运行期文本行（`Z62_LABEL_DYNAMIC_FIRST` 起），每行三个语言 bank、每条最多 63 个 UTF-16 码元。更新时重新打包三组 bank 并重算全部 36 种语言的偏移表；`z62_labels_dynamic_id(row)` 返回行文本 ID，`z62_labels_dynamic_style(row, style)` 设置样式，`z62_labels_clear_dynamic(row)` 清空该行。静态词表末尾与动态区之间保留一个未使用的 ID 间隔（`Z62_LABEL_DYNAMIC_GAP`），避免把静态末尾偏移暴露给动态区。当前没有任何菜单使用这组 API，只在词表与字体表层面预留。

## 字体

本地化构建在 `menu_golden_font.h` 中使用 Z6II C 1.70 运行期核对过的字体根地址（faces `0x10c10bbc`、sizes `0x10c10c1c`、groups `0x1094c048`、style classes `0x1094c090`），并且只打包本地化菜单真正需要的字形：`.notdef`、`分`，`--battery-percent` 追加 8 个电量字形，`--grid` 追加 `割`、`金`、`黃`、`黄`。未启用 `--menu-locale` 时字体代码路径与地址保持原样，生成的镜像与改动前逐字节一致。

## 使用与检查

1. 已有兼容加载器时备份卡上的 `Z62APP.BIN` 和 `Z62MOD.CFG`。写卡完成后关机并取出电池再换入测试模块，不要把模块当作固件升级包。
2. 构建带本地化的镜像（`--menu-locale` 需配合 `--grid`、`--battery-percent`、`--focal-length`、`--waveform`、`--raw12-video` 或 `--raw-menu-test` 之一）：

```sh
python3 z62_extensions/tools/build.py --grid --battery-percent --waveform --menu-locale --output artifacts/locale/ui/Z62APP.BIN --force
python3 z62_extensions/tools/build.py --profile release --menu-locale --output artifacts/locale/full/Z62APP.BIN --force
python3 tests/check_menu_locale.py
python3 tests/check_menu_locale.py artifacts/locale/full/Z62APP.BIN
```

3. 在机身设定菜单切换语言：检查简体、繁体、英文、其他语言回退、缺字、切换后重进菜单、开关保存和重启。异常时等待写卡完成、关机后恢复原模块。
4. 检查各三级子菜单的当前值是否跟随状态更新（例如切换 `ZRV card` 和 `Suppress MOV` 后返回父页的当前值）。

## 已知限制

- 尚未真机验证。构建与二进制词表检查已通过；QEMU（目的地码 9 大陆区域、简体中文）已验证设定根行 `画幅辅助线` 与画幅辅助线子页 `关闭` 等词表行能正常显示（见[研究笔记](research-notes.md#locale-c170)），但 `--battery-percent`/`--grid` 字形、繁体、切换语言后重进菜单、INFO 页与真机显示/保存/重启仍待测。
- 静态词表和扩展后的原厂表放在模块 BSS 中，`--profile release --menu-locale` 的模块内存由约 538 KiB 增至约 1.0 MiB（`--profile nightly --menu-locale` 约 1.3 MiB）。加载器可用的内存上限以及与其他大模块共存的能力尚未验证。
- OpenGate 片幅/帧率菜单、竖屏扩展菜单、`menu_locale.h` 旧路径（`0x116bd1c0` 开头的旧根地址在当前 C1.70 上不匹配，仍走 ASCII 回退）没有接入本词表；这些菜单仍显示英文动态标签。
- 仅在文本表根地址为 `texts 0x116c1ffc` / `styles 0x11081940` / `offsets 0x116c1f6c` / `attrs 0x116c208c`、字体根地址如上时安装；不匹配时不替换任何表，菜单退回 ASCII 标签；此情况下 INFO 信息页不打开，视频波形子页隐藏需要扩展文本 ID 的 `RAW LOG(REC)` 选项，但根菜单和其余波形选项仍可用。
- 中文译文来自 PR #7 的词表与术语约定，未逐条人工校对；繁体按台湾用语填写。

## 相关文档

- [构建与发布指南](building.md)：`--menu-locale` 参数、profile 与分组说明
- [研究笔记](research-notes.md#locale-c170)：文本表与字体根地址的验证记录
- [英文版](#english)

# English

[中文](#统一菜单本地化) | **English** | [Back to home](../README.en.md)

# Menu localization

Experimental Z6II C 1.70 feature, enabled by default in the `release` profile; add `--menu-locale` explicitly for other builds. At boot the module switches its own setup-menu rows from dynamic ASCII labels to native text-table IDs. Simplified and Traditional Chinese use the catalog translations; other languages fall back to English. There is no separate language switch; labels follow the camera language. When the runtime text-table roots or the required font tables do not match, the English ASCII menus stay in place.

## Behavior and scope

- The plugin `plugins/menu_locale.c` (entry `z62_plugin_menu_locale_install`) installs the catalog at boot. The stock ROM text bases stay untouched; only the style, offset and attribute tables are replaced by extended tables in module BSS (the 0x9e4 stock entries are copied unchanged and new IDs start at 0x9e5).
- Labels are declared in `z62_extensions/sdk/menu_labels.def`, one `LABEL(number,key,"English","Simplified","Traditional")` per line. The three UTF-16 banks are packed contiguously and shared by all 36 languages (language 8 Simplified, 9 Traditional, the rest English).
- Localized rows: setup root `RAW video recording`, `Exposure index`, `Framing guide`, `Battery percent`, `Focal length`; RAW page `Off`, `ZRV card: Auto/A (CFB)/B (SD)`, `Suppress MOV: Off/On`; ZRV card page `Auto`; Suppress MOV page `Off`/`On`; EI page `Off`; Framing guide page `Off`; the `Histogram display` row label injected into the photo and movie shooting menus; `RAW LOG(REC)` in the video waveform page; `Off`/`On` in the grid, battery and focal-length switches; and the grid `Golden ratio` row.
- Unchanged labels: the root `hacked by imjiong` row and its `INFO` value, row value text (`12-bit`, `HIST`/`WAVE`/`RGB`/`LIN`/`LOG`, `EI 100`–`EI 400`, framing ratios, the ZRV card and Suppress MOV option text), `RAW LIN(REC)` in the waveform page, and the grid `4x4`/`3x3` rows (plus `2x2` with `--grid-2x2`). The 7 INFO page rows reference the `INFO_*` catalog entries in locale builds (same English copy; the two Chinese lines still use the embedded bitmap).
- The catalog is compiled per feature. Normal builds do not define `Z62_CATALOG_ALL`, so unused catalog titles only reserve a number and stay out of the image. `tests/check_menu_locale.py` preprocesses the catalog with each build's real defines and checks that every selected label in all three languages is in the image and that unselected labels are absent.

## Reserved dynamic text

`z62_labels_set_dynamic(row, en, cn, tw)` reserves 8 runtime text rows from `Z62_LABEL_DYNAMIC_FIRST`, each with three language banks of up to 63 UTF-16 code units. Updating a row repacks the three banks and recomputes the offset tables for all 36 languages. `z62_labels_dynamic_id(row)` returns the row text ID, `z62_labels_dynamic_style(row, style)` sets its style and `z62_labels_clear_dynamic(row)` empties it. One unused ID gap (`Z62_LABEL_DYNAMIC_GAP`) separates the static catalog from the dynamic area. No menu uses this API yet; it is reserved in the label and font tables only.

## Fonts

Locale builds use the Z6II C 1.70 font roots verified at runtime in `menu_golden_font.h` (faces `0x10c10bbc`, sizes `0x10c10c1c`, groups `0x1094c048`, style classes `0x1094c090`) and pack only the glyphs the localized rows need: `.notdef`, `分`, plus 8 battery glyphs with `--battery-percent` and `割`, `金`, `黃`, `黄` with `--grid`. Without `--menu-locale` the font path and addresses are unchanged and the generated images are byte-identical to before.

## Usage and checks

1. With a compatible loader, back up `Z62APP.BIN` and `Z62MOD.CFG` on the card. Wait for writes to finish, switch off, remove the battery and swap the module. Do not treat the module as a firmware update.
2. Build a localized image (`--menu-locale` requires one of `--grid`, `--battery-percent`, `--focal-length`, `--waveform`, `--raw12-video`, `--raw-menu-test`):

```sh
python3 z62_extensions/tools/build.py --grid --battery-percent --waveform --menu-locale --output artifacts/locale/ui/Z62APP.BIN --force
python3 z62_extensions/tools/build.py --profile release --menu-locale --output artifacts/locale/full/Z62APP.BIN --force
python3 tests/check_menu_locale.py
python3 tests/check_menu_locale.py artifacts/locale/full/Z62APP.BIN
```

3. Switch the camera language in the setup menu: check Simplified, Traditional, English, other-language fallback, missing glyphs, re-entering menus after switching, option persistence and reboot. If anything looks wrong, wait for card writes, switch off and restore the previous module.
4. Open the submenus and confirm the displayed current value follows state changes (for example after switching `ZRV card` or `Suppress MOV`).

## Known limitations

- Not yet verified on hardware. Builds and the binary catalog check pass; QEMU with destination code 9 (mainland China, Simplified Chinese) already shows localized catalog rows such as `画幅辅助线` and `关闭` (see the [research notes](research-notes.md#locale-c170)). The `--battery-percent`/`--grid` glyphs, Traditional Chinese, re-entering menus after a language switch, the INFO page and real-camera display, persistence and reboot are still untested.
- The static catalog and the extended native tables live in module BSS: the module memory grows from about 538 KiB to about 1.0 MiB for `--profile release --menu-locale` (about 1.3 MiB for `--profile nightly --menu-locale`). The loader's memory budget and coexistence with other large modules are unverified.
- The OpenGate size/frame-rate menu, the portrait extension menus and the legacy `menu_locale.h` path (its `0x116bd1c0` roots do not match current C 1.70, so it falls back to ASCII) are not wired to this catalog; those menus still show English dynamic labels.
- Tables are installed only when the roots are `texts 0x116c1ffc` / `styles 0x11081940` / `offsets 0x116c1f6c` / `attrs 0x116c208c` and the font roots match the addresses above. Otherwise nothing is replaced and the menus fall back to ASCII labels; the INFO page then does not open, and the video waveform page hides `RAW LOG(REC)` because it requires an extended text ID, but the root menu and other waveform options remain available.
- Chinese translations follow the PR #7 catalog and terminology and were not proofread line by line; Traditional uses Taiwanese terms.

## Related documents

- [Building guide](building.md): `--menu-locale`, profiles and feature groups
- [Research notes](research-notes.md#locale-c170): verification record for the text-table and font roots
