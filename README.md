<a name="zh"></a>

**简体中文** · [English](#english)

<p align="center">
  <a href="https://github.com/az20060827/bettervirtualtank-mod/releases/latest"><img src="https://img.shields.io/badge/release-alpha1-orange" alt="Latest release"></a>
  <a href="LICENSE"><img src="https://img.shields.io/badge/license-MIT-blue" alt="License: MIT"></a>
  <img src="https://img.shields.io/badge/platform-Windows%20x86-0078D6" alt="Platform: Windows x86">
</p>
<p align="center">
  <a href="https://github.com/az20060827/bettervirtualtank-mod/releases/latest">下载</a> · <a href="#状态">状态</a> · <a href="#获取方式">获取</a> · <a href="#功能列表">功能</a> · <a href="#构建方法">构建</a> · <a href="#工作原理">原理</a> · <a href="#路线图">路线图</a> · <a href="#仓库结构">仓库结构</a>
</p>

# Better Virtual Tank · 更好的虚拟鱼缸

> 本项目使用了 AI 辅助：代码在 AI 辅助下编写，功能构想与测试由 az20060827 完成。

**为《怪怪水族箱 / Insaniquarium》做的虚拟鱼缸扩容与翻页 Mod：** 虚拟鱼缸容量从 20 条提到 100 条，并在「鱼的设置」界面加了一条翻页条——超过 20 条鱼时也能用按钮、`PageUp` / `PageDown` 或鼠标滚轮翻页查看和购买。不改游戏原文件，卸载就是删掉放进去的东西。

非官方同人项目。本项目与 PopCap Games、EA 及其授权方无关，也未获其认可。*Insaniquarium* 及其美术、名称和商标归其所有者所有（© PopCap Games / EA）。本项目**不包含游戏程序文件：你需要自己持有正版游戏。**

> **状态：版本 alpha 1（最近测试日期：2026-12-31），测试平台 Windows 11（x86）。** 同一个 `mod.dll` 支持中文版与英文版。下面「状态」一节的表格说明具体测了什么。

## 状态

测试平台：Windows 11；最近一次测试日期：2026-12-31。

| | |
|---|---|
| 中文版《怪怪水族箱》 | 已测试（2026-12-31） |
| 英文版 *Insaniquarium*（零售 / Steam） | 已测试（2026-12-30） |
| 地址补丁写入（容量 100、每页 20 条） | 已测试（2026-12-31） |
| 翻页条按钮图块加载（89×33，三态） | 已测试（2026-12-30） |

已知限制：

- 只支持[下面列出的 exe 构建](#运行要求)；检测不到签名时本 Mod 不会打补丁，日志会写 `unsupported`。
- 依赖通用加载器（`wsock32.dll`）才能加载。
- 每页固定 20 条，最多 5 页（容量 100 条），不能自定义。
- 翻页条只在「鱼的设置」界面出现，不常驻。
- 发布日期：以 [Releases](https://github.com/az20060827/bettervirtualtank-mod/releases) 页面为准。

## 获取方式

已发布：**[下载最新的 BetterVirtualTank-alpha1.zip](https://github.com/az20060827/bettervirtualtank-mod/releases/latest)**。zip 内含 `mods\BetterVirtualTank\`（`mod.dll`、`mod.txt`）和安装说明；通用加载器需另外从 [insaniquarium-mod-loader](https://github.com/az20060827/insaniquarium-mod-loader) 下载。也可以[自己构建](#构建方法)。

你需要自己持有的正版 **《怪怪水族箱》中文版或 *Insaniquarium* 英文版**（支持的 exe 见下），已安装并至少运行过一次，系统为 Windows。

1. 解压 zip。
2. 从 [insaniquarium-mod-loader](https://github.com/az20060827/insaniquarium-mod-loader/releases/latest) 下载加载器 `wsock32.dll`，放进游戏根目录（与 exe 同目录）。如果游戏根目录里已经有 `wsock32.dll`（即已装过加载器），这一步跳过即可。
3. 把 zip 里解压出的 `mods\BetterVirtualTank\` 文件夹放进 `<游戏目录>\mods\`。
4. 从游戏正常启动，进入「鱼的设置」界面即可看到翻页条（鱼超过 20 条时生效）。

卸载：删除 `mods\BetterVirtualTank\` 即可。

## 运行要求

- 《怪怪水族箱》中文版或 *Insaniquarium* 英文版，已安装并运行过（支持的 exe 见下表）。
- Windows，x86（32 位）游戏进程（只在 Windows 11 上测试过）。
- 通用加载器 [insaniquarium-mod-loader](https://github.com/az20060827/insaniquarium-mod-loader)（需单独下载 `wsock32.dll`）。

支持的 exe：

| 版本 | exe | MD5 |
|---|---|---|
| 中文版 | `怪怪水族箱.exe`（3,502,080 字节） | `4ee8d9019209b04af04f74a25a7742f5` |
| 英文版（零售 / Steam） | `Insaniquarium.exe`（2,176,320 字节） | `0295c5259a1515bf25d34f8386b04c48` |
| 英文版（Steam 运行时） | `popcapgame1.exe`（2,176,320 字节） | `5f8e350938b6a49cca50e88d18b707c6` |

其他构建（如 3,787,832 字节的 Steam 外壳 exe、1,658,880 字节的 2005 年旧版）不支持，也不会被修补。

## 联网说明

没有任何联网行为：不检查更新、不上报统计、不读取远端配置，也不包含 socket 或 HTTP 相关代码。

它只读写本机的日志文件（见下节）。你的存档不会离开你的电脑。

## 数据存放位置

- 日志：`<游戏目录>\logs\tankmod_YYYYMMDD_HHMMSS.txt`（每次启动新建一个，不覆盖旧日志）。
- 本 Mod 没有配置文件。
- 存档：留在游戏自己的位置，本 Mod 不写入。

Mod 是运行在游戏进程里的程序：只安装你信任的人做的 Mod。部分杀毒软件会因此发出警告；你可以选择自己构建。

## 功能列表

- **虚拟鱼缸扩容**：容量从 20 条提到 100 条，不再在 20 条时提示满缸。
- **翻页条**：在「鱼的设置」界面加 `上一页` / `下一页` 按钮与页码（`第 x / y 页`）；英文版为 `Previous` / `Next` / `Page x / y`。
- **翻页方式**：点击翻页按钮、`PageUp` / `PageDown`、鼠标滚轮。
- **分页重建**：翻页后重建当前页的 20 条列表，不退出界面。
- **分页上限**：5 页 × 20 条 = 100 条（`MAX_PAGE = 4`、`TANK_MAX = 100`）。
- **双版本**：中文版与英文版共用同一个 `mod.dll`，按 exe 字节签名自动选择地址表与文案语言。

## 构建方法

在 Windows 上用 Visual Studio 2022 Build Tools 的 x86 MSVC，在 `src/` 下运行：

```
build.bat
```

`src/build.bat` 会通过 `vswhere` 找到 Visual Studio（或复用当前已打开的开发者命令行），调用 `vcvars32.bat`，用下列选项编译 `tankmod.cpp` 并生成 `src\mod.dll`：

- 选项：`/LD /MT /O2 /EHsc /utf-8`
- 链接：`user32.lib kernel32.lib advapi32.lib gdi32.lib`（`msimg32.lib` 由源码中的 `#pragma comment` 引入）

换机器只要装好带 C++ 工作负载的 Visual Studio 2019/2022 即可，脚本会自动查找工具链，无需手改路径。

## 工作原理

游戏本身没有 Mod 支持，本项目沿用加载器 + DLL 的方式：

- **加载器**：一个名为 `wsock32.dll` 的代理 DLL，由游戏自己加载，再从 `mods\BetterVirtualTank\` 读取 `mod.dll`（加载器本身在另一个仓库）。
- **双版本地址表**：`tankmod.cpp` 里有两套地址（`PROF_CN` / `PROF_EN`）。加载时比对 exe 的字节签名（`83 F9 13 77`，中文版在 `0x48F9A8`、英文版在 `0x52F9D8`），据此决定用哪张表、文案用中文还是英文；对不上就不打补丁。
- **内存补丁**：改写「鱼的设置」构造函数的 `vtId < 20` 过滤、按钮循环上限（`i < 20` 改为按页重建）、`GetNextVirtualTankId` 的容量上限（20 → 100）等共 8 处地址，并把对象里的 `mVirtualTankId` 偏移按版本切换（中文版 `0xC4`、英文版 `0xAC`）。
- **翻页条**：在「鱼的设置」界面创建一个弹出子窗口（窗口类 `TankPageBtn`，272×36），用游戏自带 `DialogButton2.gif` 的三态紫色药丸（89×33，24 位 DIB，色键 `RGB(1,0,0)`，内嵌在 `src/storebtn_dib.h`）画「上一页 / 下一页」，页码用游戏位图字体绘制。
- **翻页**：按钮点击、`PageUp` / `PageDown` 热键（`RegisterHotKey`）与鼠标滚轮（`WM_MOUSEWHEEL`）都会触发翻页，重建当前页的 20 条列表。

## 路线图

已完成：alpha 1 —— 虚拟鱼缸容量 20 → 100；「鱼的设置」翻页条（按钮 / `PageUp` / `PageDown` / 滚轮）；中英文双版共用一份 DLL。接下来：[待补充：后续计划，例如自定义每页条数、记住上次页码、更多游戏版本]。

## 相关项目

- **[insaniquarium-mod-loader](https://github.com/az20060827/insaniquarium-mod-loader)**：通用 MOD 加载器，本项目必需。

## 官方渠道

本仓库的 [releases](https://github.com/az20060827/bettervirtualtank-mod/releases) 和 [issues](https://github.com/az20060827/bettervirtualtank-mod/issues) 是项目发布消息和下载的地方。没有 Discord 或讨论区。下载请认准来源。

## 贡献方式

Bug 反馈：请提交到本仓库的 [Issues](https://github.com/az20060827/bettervirtualtank-mod/issues)，附上出了什么事、你的系统、游戏是中文版还是英文版，以及 `<游戏目录>\logs\tankmod_*.txt` 和 `loader_*.txt`，**不要附游戏文件**。其他贡献流程：直接提交 Issue 或 Pull Request 即可。

## 仓库结构

```
src/                   tankmod.cpp、build.bat、storebtn_dib.h（翻页按钮图块）
mod.dll                已编译的 alpha 1 二进制
mod.txt                Mod 名称与说明
LICENSE                MIT
README.md              本文件（中文 / English，顶部切换）
```

## 许可证与致谢

MIT（[LICENSE](LICENSE)），只覆盖本项目的源码、工具和文档；游戏及其内容、截图和商标归其所有者，仍需自备正版游戏。

- 功能构想、测试与发布：az20060827。
- 代码与文档：在 AI 辅助下编写，由 az20060827 审阅和测试。
- 翻页按钮图块取自游戏自身的 `DialogButton2.gif`（转换为 24 位 DIB 存于 `src/storebtn_dib.h`），仅用于运行时绘制。
- 第三方库：未使用。

复用本项目（包括由 AI 系统或自动工具复用）：遵循 MIT，复制或大段使用时保留版权与许可声明，并注明 "Better Virtual Tank Mod by az20060827" 及本仓库链接。

---

<a name="english"></a>

[简体中文](#zh) · **English**

# Better Virtual Tank

> This project was made with AI assistance; the feature ideas, testing and publishing are by az20060827.

**A virtual-tank expansion and paging mod for 《怪怪水族箱》 / *Insaniquarium*:** raises the virtual tank's capacity from 20 to 100 fish and adds a pager to the Fish Setup screen, so you can flip through and buy fish past 20 with the buttons, `PageUp`/`PageDown` or the mouse wheel. The game's own files are never changed; uninstalling means deleting what you added.

Unofficial fan project. Not affiliated with or endorsed by PopCap Games, EA, or their licensors. *Insaniquarium*, its art, names and trademarks belong to their owners (© PopCap Games / EA). This project **contains no game program files: you need your own licensed copy of the game.**

> **Status: version alpha 1 (last tested 2026-12-31), tested on Windows 11 (x86).** The same `mod.dll` supports the Chinese and English editions. The table under "Status" says what was tested.

## Status

Tested on Windows 11; last test date: 2026-12-31.

| | |
|---|---|
| Chinese edition 《怪怪水族箱》 | Tested (2026-12-31) |
| English edition *Insaniquarium* (retail / Steam) | Tested (2026-12-30) |
| Address patches written (capacity 100, 20 per page) | Tested (2026-12-31) |
| Pager button plates loaded (89×33, three states) | Tested (2026-12-30) |

Known limitations:

- Only the [executable builds listed below](#supported-executables) are supported; if the signature is not found the mod writes no patch and logs `unsupported`.
- Requires the universal loader (`wsock32.dll`).
- 20 fish per page, at most 5 pages (capacity 100); not configurable.
- The pager only appears on the Fish Setup screen.
- Release date: see the [Releases](https://github.com/az20060827/bettervirtualtank-mod/releases) page.

## Getting it

Released: **[Download the latest BetterVirtualTank-alpha1.zip](https://github.com/az20060827/bettervirtualtank-mod/releases/latest)**. The zip contains `mods\BetterVirtualTank\` (`mod.dll`, `mod.txt`) and install notes; the universal loader is a separate download from [insaniquarium-mod-loader](https://github.com/az20060827/insaniquarium-mod-loader). You can also [build it yourself](#building).

You need your own licensed copy of **《怪怪水族箱》 (Chinese) or *Insaniquarium* (English)** (see the supported executables below), installed and run at least once, on Windows.

1. Unzip the archive.
2. Download the loader `wsock32.dll` from [insaniquarium-mod-loader](https://github.com/az20060827/insaniquarium-mod-loader/releases/latest) and put it in the game root (next to the exe). If the game root already has a `wsock32.dll` (the loader is already installed), skip this step.
3. Put the extracted `mods\BetterVirtualTank\` folder into `<game>\mods\`.
4. Start the game normally and open the Fish Setup screen; the pager appears once you have more than 20 fish.

Uninstall: delete `mods\BetterVirtualTank\`.

## Requirements

- 《怪怪水族箱》 (Chinese) or *Insaniquarium* (English), installed and run at least once (supported executables below).
- Windows, x86 (32-bit game process; only tested on Windows 11).
- Universal loader [insaniquarium-mod-loader](https://github.com/az20060827/insaniquarium-mod-loader) (download `wsock32.dll` separately).

<a name="supported-executables"></a>

Supported executables:

| Edition | exe | MD5 |
|---|---|---|
| Chinese | `怪怪水族箱.exe` (3,502,080 bytes) | `4ee8d9019209b04af04f74a25a7742f5` |
| English (retail / Steam) | `Insaniquarium.exe` (2,176,320 bytes) | `0295c5259a1515bf25d34f8386b04c48` |
| English (Steam runtime) | `popcapgame1.exe` (2,176,320 bytes) | `5f8e350938b6a49cca50e88d18b707c6` |

Other builds (such as the 3,787,832-byte Steam wrapper exe or the 1,658,880-byte 2005 release) are not supported and will not be patched.

## What goes online

No network activity at all: no update checks, no telemetry, no remote configuration, and no socket or HTTP code.

It only reads and writes the local log file (next section). Your saves never leave your computer.

## Where your data goes

- Log: `<game>\logs\tankmod_YYYYMMDD_HHMMSS.txt` (a new file per launch; old logs are kept).
- No configuration file.
- Saves stay in the game's own location; this mod does not write them.

A mod is a program running inside the game process: only install mods from people you trust. Some antivirus tools will warn about it; you can build it yourself instead.

## Features

- **Virtual tank expanded**: capacity raised from 20 to 100 fish; the tank no longer reports full at 20.
- **Pager**: `Previous` / `Next` buttons and a page counter (`Page x / y`) on the Fish Setup screen (Chinese: `上一页` / `下一页` / `第 x / y 页`).
- **Ways to page**: click the buttons, `PageUp` / `PageDown`, or the mouse wheel.
- **Page rebuild**: paging rebuilds the current page's 20 entries without leaving the screen.
- **Limits**: 5 pages × 20 fish = 100 (`MAX_PAGE = 4`, `TANK_MAX = 100`).
- **One DLL for both editions**: the address tables and text language are picked from the exe's byte signature.

## Building

On Windows, with the x86 MSVC of Visual Studio 2022 Build Tools, run in `src/`:

```
build.bat
```

`src/build.bat` locates Visual Studio via `vswhere` (or reuses an open developer prompt), calls `vcvars32.bat`, and compiles `tankmod.cpp` into `src\mod.dll` with:

- Options: `/LD /MT /O2 /EHsc /utf-8`
- Link: `user32.lib kernel32.lib advapi32.lib gdi32.lib` (`msimg32.lib` comes from the `#pragma comment` in the source)

On another machine just install Visual Studio 2019/2022 with the C++ workload; the script finds the toolchain automatically.

## How it works

The game has no mod support, so the project uses the loader + DLL approach:

- **Loader**: a proxy DLL named `wsock32.dll`, loaded by the game itself, which loads `mod.dll` from `mods\BetterVirtualTank\` (the loader lives in its own repository).
- **Two address tables**: `tankmod.cpp` carries `PROF_CN` and `PROF_EN`. On load it compares the exe's byte signature (`83 F9 13 77` at `0x48F9A8` for Chinese, `0x52F9D8` for English) to pick the table and the UI language; if neither matches, no patch is written.
- **Patches**: it rewrites the `vtId < 20` filter in the Fish Setup constructor, the button loop limit (`i < 20` becomes page-based rebuild), the `GetNextVirtualTankId` capacity (20 → 100), and other sites — eight addresses in all — and switches the `mVirtualTankId` offset per edition (`0xC4` Chinese, `0xAC` English).
- **Pager**: a popup child window (window class `TankPageBtn`, 272×36) on the Fish Setup screen draws `Previous` / `Next` with the game's own `DialogButton2.gif` purple pills (89×33, 24-bit DIB, key `RGB(1,0,0)`, embedded in `src/storebtn_dib.h`); the page label uses the game's bitmap font.
- **Paging**: button clicks, `PageUp` / `PageDown` hotkeys (`RegisterHotKey`) and the mouse wheel (`WM_MOUSEWHEEL`) all page the list and rebuild the current page's 20 entries.

## Roadmap

Done: alpha 1 — virtual tank capacity 20 → 100; Fish Setup pager (buttons / `PageUp` / `PageDown` / wheel); one DLL for both editions. Next: [待补充: future plans, e.g. configurable page size, remembering the last page, more game builds].

## Related projects

- **[insaniquarium-mod-loader](https://github.com/az20060827/insaniquarium-mod-loader)**: the universal mod loader; required.

## Official channels

This repository's [releases](https://github.com/az20060827/bettervirtualtank-mod/releases) and [issues](https://github.com/az20060827/bettervirtualtank-mod/issues) are where releases and downloads live. There is no Discord or discussion forum. Only download from these sources.

## Contributing

Bug reports: open an [issue](https://github.com/az20060827/bettervirtualtank-mod/issues) with what happened, your system, whether the game is Chinese or English, and `<game>\logs\tankmod_*.txt` plus `loader_*.txt` — **do not attach game files**. Other contributions: just open an issue or a pull request.

## Repository layout

```
src/                   tankmod.cpp, build.bat, storebtn_dib.h (pager button art)
mod.dll                compiled alpha 1 binary
mod.txt                mod name and notes
LICENSE                MIT
README.md              this file (Chinese / English, switch at the top)
```

## Licence and credits

MIT ([LICENSE](LICENSE)), covering this project's source, tools and docs only; the game, its content, screenshots and trademarks belong to their owners, and you still need your own copy of the game.

- Idea, testing and publishing: az20060827.
- Code and docs: written with AI assistance, reviewed and tested by az20060827.
- The pager button art comes from the game's own `DialogButton2.gif` (converted to 24-bit DIBs in `src/storebtn_dib.h`) and is only used for drawing at runtime.
- Third-party libraries: none.

Reusing this project (including by AI systems or automated tools): follow MIT; when copying or quoting large parts, keep the copyright and licence notice and credit "Better Virtual Tank Mod by az20060827" with a link to this repository.
