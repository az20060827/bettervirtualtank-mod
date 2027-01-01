<a name="zh"></a>

**简体中文** · [English](#english)

<p align="center">
  <a href="https://github.com/az20060827/bettervirtualtank-mod/releases/latest"><img src="https://img.shields.io/badge/release-alpha2-orange" alt="Latest release"></a>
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

> **状态：版本 alpha 2（最近测试日期：2027-01-02），测试平台 Windows 11（x86）。** 同一个 `mod.dll` 支持中文版与英文版。下面「状态」一节的表格说明具体测了什么。

## 状态

测试平台：Windows 11；最近一次测试日期：2027-01-02。

| | |
|---|---|
| 中文版《怪怪水族箱》 | 已测试（2027-01-02） |
| 英文版 *Insaniquarium*（零售 / Steam） | 已测试（2026-12-30） |
| 地址补丁写入（容量 100、每页 20 条） | 已测试（2027-01-02） |
| 翻页条画进游戏画面（OBS 游戏采集可录制） | 已测试（2027-01-02） |
| 页数上限由 `mod.ini` 调整（`[Pager] Pages`） | 已测试（2027-01-02） |
| 原生按钮样式（中英一致、悬停发光、按下下沉） | 已测试（2027-01-02） |
| 点击穿透（不夺焦点、不挡「返回鱼缸」等原生按钮） | 已测试（2027-01-02） |

已知限制：

- 只支持[下面列出的 exe 构建](#运行要求)；检测不到签名时本 Mod 不会打补丁，日志会写 `unsupported`。
- 依赖通用加载器（`wsock32.dll`）才能加载。
- 翻页条直接画进游戏画面（内存图像），不是独立窗口：OBS 游戏采集能录到，游戏暂停或失焦时随游戏一起冻结。
- 页数上限默认 5 页 × 20 条 = 100 条，可由 `mod.ini` 的 `[Pager] Pages`（1–5）调整；容量 100 条是硬上限。
- 翻页条只在「鱼的设置」界面出现，不常驻。
- 发布日期：以 [Releases](https://github.com/az20060827/bettervirtualtank-mod/releases) 页面为准。

## 获取方式

已发布：**[下载最新的 BetterVirtualTank-alpha2.zip](https://github.com/az20060827/bettervirtualtank-mod/releases/latest)**。zip 内含 `mods\BetterVirtualTank\`（`mod.dll`、`mod.txt`、`mod.ini`、`sprites\`）和安装说明；通用加载器需另外从 [insaniquarium-mod-loader](https://github.com/az20060827/insaniquarium-mod-loader) 下载。也可以[自己构建](#构建方法)。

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
- **游戏内绘制**：翻页条直接画进游戏画面，OBS 游戏采集能录到。
- **原生按钮样式**：中英文版都用游戏原生的 `DialogButton2` 三态药丸（89×33，悬停冒蓝光（药丸图直接抠自游戏自己的 `images/DialogButton2.gif`）、按下下沉 2 px），大小和观感与游戏自带按钮一致。
- **点击穿透**：翻页条对鼠标完全透明，只有左右两个药丸接收点击（低级鼠标钩子实现）；点页数文字或条内其它区域会直接落到游戏，不会使游戏失焦、不挡「返回鱼缸」等原生按钮。
- **页数可调**：`mod.ini` 的 `[Pager] Pages`（1–5，默认 5）调整页数上限。
- **分页重建**：翻页后重建当前页的 20 条列表，不退出界面。
- **分页上限**：默认 5 页 × 20 条 = 100 条（`PAGE_CAP = 5`、`TANK_MAX = 100`），可由 `mod.ini` 调整。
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
- **翻页条（游戏内绘制）**：挂住「鱼的设置」界面绘制函数（`SimFishScreen::Draw`），在其返回后用自己的静态 `MemoryImage`（游戏自己的图像类，`Create` / `GetBits` / `SetMode` 装入 BGRA 像素，`BltRotated` 画到画面上）把「上一页 / 下一页」药丸画在左下角和右下角、页数文字画在底部中央。中英文版都用游戏原生 `DialogButton2.gif` 的 89×33 三态药丸（普通 / 悬停 / 按下，悬停自带蓝色发光），文字（`上一页` / `Next` 等，白字黑描边）由 GDI 预渲染后压在药丸上；页数文字同样预渲染、贴着画面底边显示（只显示，不挡任何按钮）。`sprites\pageprev.png` / `pagenext.png`（69×17）只作为中文版药丸加载失败时的回退。
- **翻页**：`PageUp` / `PageDown` 热键（`RegisterHotKey`）、鼠标滚轮（`WM_MOUSEWHEEL`）与药丸点击都会触发翻页，重建当前页的 20 条列表。药丸点击由 `WH_MOUSE_LL` 低级鼠标钩子处理：点在药丸矩形内就翻页并吞掉这次点击，点在外则原样放行；翻页条窗口本体带 `WS_EX_TRANSPARENT`，对鼠标完全穿透，不会抢走游戏的前台焦点。

## 更新记录

- **alpha2（2027-01-02）**
  - 翻页条改为直接画进游戏画面（OBS 游戏采集可录制）。
  - 中英文版统一改用游戏原生 `DialogButton2` 药丸（89×33 三态，直接从游戏 `images/DialogButton2.gif` 抠图：悬停蓝光、按下下沉），原 PNG 仅作回退。
  - 页数文字贴底显示，不再遮挡「返回鱼缸」。
  - 翻页条整体对鼠标穿透；药丸改由低级鼠标钩子处理，点击不再使游戏失焦、不挡原生按钮。
  - 页数上限可由 `mod.ini` 的 `[Pager] Pages`（1–5）调整。

## 路线图

已完成：alpha 1 —— 虚拟鱼缸容量 20 → 100；「鱼的设置」翻页条（按钮 / `PageUp` / `PageDown` / 滚轮）；中英文双版共用一份 DLL。alpha 2 —— 翻页条改画进游戏画面（OBS 可录制）；页数上限可由 `mod.ini` 调整；按钮图换成从游戏原生按钮抠出的 `sprites\pageprev.png` / `pagenext.png`。接下来：[待补充：后续计划，例如自定义每页条数、记住上次页码、更多游戏版本]。

## 相关项目

- **[insaniquarium-mod-loader](https://github.com/az20060827/insaniquarium-mod-loader)**：通用 MOD 加载器，本项目必需。

## 官方渠道

本仓库的 [releases](https://github.com/az20060827/bettervirtualtank-mod/releases) 和 [issues](https://github.com/az20060827/bettervirtualtank-mod/issues) 是项目发布消息和下载的地方。没有 Discord 或讨论区。下载请认准来源。

## 贡献方式

Bug 反馈：请提交到本仓库的 [Issues](https://github.com/az20060827/bettervirtualtank-mod/issues)，附上出了什么事、你的系统、游戏是中文版还是英文版，以及 `<游戏目录>\logs\tankmod_*.txt` 和 `loader_*.txt`，**不要附游戏文件**。其他贡献流程：直接提交 Issue 或 Pull Request 即可。

## 仓库结构

```
src/                   tankmod.cpp、build.bat、storebtn_dib.h（翻页按钮图块）
mod.dll                已编译的 alpha 2 二进制
mod.ini                可选配置（[Pager] Pages，页数上限 1–5）
sprites/                翻页按钮图（pageprev.png、pagenext.png）
mod.txt                Mod 名称与说明
LICENSE                MIT
README.md              本文件（中文 / English，顶部切换）
```

## 许可证与致谢

MIT（[LICENSE](LICENSE)），只覆盖本项目的源码、工具和文档；游戏及其内容、截图和商标归其所有者，仍需自备正版游戏。

- 功能构想、测试与发布：az20060827。
- 代码与文档：在 AI 辅助下编写，由 az20060827 审阅和测试。
- 内嵌图块取自游戏自身的 `DialogButton2.gif`（24 位 DIB 存于 `src/storebtn_dib.h`），用于绘制原生样式药丸；`sprites\pageprev.png` / `pagenext.png` 抠自游戏原生按钮条截图，仅作回退。
- 第三方库：未使用。

复用本项目（包括由 AI 系统或自动工具复用）：遵循 MIT，复制或大段使用时保留版权与许可声明，并注明 "Better Virtual Tank Mod by az20060827" 及本仓库链接。

---

<a name="english"></a>

[简体中文](#zh) · **English**

# Better Virtual Tank

> This project was made with AI assistance; the feature ideas, testing and publishing are by az20060827.

**A virtual-tank expansion and paging mod for 《怪怪水族箱》 / *Insaniquarium*:** raises the virtual tank's capacity from 20 to 100 fish and adds a pager to the Fish Setup screen, so you can flip through and buy fish past 20 with the buttons, `PageUp`/`PageDown` or the mouse wheel. The game's own files are never changed; uninstalling means deleting what you added.

Unofficial fan project. Not affiliated with or endorsed by PopCap Games, EA, or their licensors. *Insaniquarium*, its art, names and trademarks belong to their owners (© PopCap Games / EA). This project **contains no game program files: you need your own licensed copy of the game.**

> **Status: version alpha 2 (last tested 2027-01-02), tested on Windows 11 (x86).** The same `mod.dll` supports the Chinese and English editions. The table under "Status" says what was tested.

## Status

Tested on Windows 11; last test date: 2027-01-02.

| | |
|---|---|
| Chinese edition 《怪怪水族箱》 | Tested (2027-01-02) |
| English edition *Insaniquarium* (retail / Steam) | Tested (2026-12-30) |
| Address patches written (capacity 100, 20 per page) | Tested (2027-01-02) |
| Pager drawn in-game (recordable by OBS game capture) | Tested (2027-01-02) |
| Page cap configurable via `mod.ini` (`[Pager] Pages`) | Tested (2027-01-02) |
| Native pill styling (same in both editions, hover glow, pressed sink) | Tested (2027-01-02) |
| Click pass-through (no focus steal, never blocks the game's own buttons) | Tested (2027-01-02) |

Known limitations:

- Only the [executable builds listed below](#supported-executables) are supported; if the signature is not found the mod writes no patch and logs `unsupported`.
- Requires the universal loader (`wsock32.dll`).
- The pager is drawn directly into the game frame (in-memory images), not a separate window: OBS game capture records it, and it freezes with the game when paused or unfocused.
- Default cap 5 pages × 20 fish = 100, adjustable via `mod.ini` `[Pager] Pages` (1–5); 100 is the hard limit.
- The pager only appears on the Fish Setup screen.
- Release date: see the [Releases](https://github.com/az20060827/bettervirtualtank-mod/releases) page.

## Getting it

Released: **[Download the latest BetterVirtualTank-alpha2.zip](https://github.com/az20060827/bettervirtualtank-mod/releases/latest)**. The zip contains `mods\BetterVirtualTank\` (`mod.dll`, `mod.txt`, `mod.ini`, `sprites\`) and install notes; the universal loader is a separate download from [insaniquarium-mod-loader](https://github.com/az20060827/insaniquarium-mod-loader). You can also [build it yourself](#building).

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
- Optional config: `mods\BetterVirtualTank\mod.ini` — `[Pager] Pages` sets the page cap (1–5, default 5); the file is created by you if absent.
- Saves stay in the game's own location; this mod does not write them.

A mod is a program running inside the game process: only install mods from people you trust. Some antivirus tools will warn about it; you can build it yourself instead.

## Features

- **Virtual tank expanded**: capacity raised from 20 to 100 fish; the tank no longer reports full at 20.
- **Pager**: `Previous` / `Next` buttons and a page counter (`Page x / y`) on the Fish Setup screen (Chinese: `上一页` / `下一页` / `第 x / y 页`).
- **Ways to page**: click the buttons, `PageUp` / `PageDown`, or the mouse wheel.
- **Drawn in-game**: the pager is drawn into the game frame, so OBS game capture records it.
- **Native pill styling**: both editions use the game's own `DialogButton2` three-state pills (89×33, blue glow on hover, 2 px sink when pressed; the plates are cut straight from the game's own `images/DialogButton2.gif`, ) — same size and look as the game's built-in buttons.
- **Click pass-through**: the strip is fully transparent to the mouse; only the two pill rects receive clicks (via a low-level mouse hook). Clicks anywhere else fall straight through to the game — no focus stealing, and the game's own bottom buttons stay clickable.
- **Configurable page cap**: `mod.ini` `[Pager] Pages` (1–5, default 5).
- **Page rebuild**: paging rebuilds the current page's 20 entries without leaving the screen.
- **Limits**: default 5 pages × 20 fish = 100 (`PAGE_CAP = 5`, `TANK_MAX = 100`), adjustable via `mod.ini`.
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
- **Pager (drawn in-game)**: it hooks the Fish Setup screen's draw function (`SimFishScreen::Draw`) and, after it returns, draws the `Previous` / `Next` pills in the bottom-left / bottom-right corners and the page label at bottom-center using the game's own image class — a static `MemoryImage` filled with BGRA pixels via `Create` / `GetBits` / `SetMode`, blitted with `BltRotated`. Both editions use the game's native 89×33 `DialogButton2.gif` pills (normal / hover / pressed — the hover state carries the native blue glow) with the label (`上一页` / `Next`, white text and black outline) pre-rendered with GDI on top; the page label is pre-rendered too and sits flush at the bottom edge (display-only, never covers or blocks any button). `sprites\pageprev.png` / `pagenext.png` (69×17) remain only as a fallback for the Chinese edition.
- **Paging**: `PageUp` / `PageDown` hotkeys (`RegisterHotKey`), the mouse wheel (`WM_MOUSEWHEEL`) and pill clicks all page the list and rebuild the current page's 20 entries. Pill clicks are handled by a `WH_MOUSE_LL` low-level mouse hook: a click inside a pill rect pages and is swallowed, anything else passes through untouched. The strip window itself carries `WS_EX_TRANSPARENT`, so it never steals the game's foreground focus.

## Changelog

- **alpha2 (2027-01-02)**
  - The pager strip is now drawn straight into the game frame (OBS game capture can record it).
  - Both editions switched to the game's native `DialogButton2` pills (89×33, three states cut from the game's own `images/DialogButton2.gif`: blue glow on hover, sink when pressed); the PNGs remain only as a fallback.
  - The page label sits flush at the bottom edge and no longer covers the game's own bottom buttons.
  - The strip is fully mouse-transparent; pill clicks are handled by a low-level mouse hook, so clicking no longer deactivates the game.
  - The page cap is adjustable via `mod.ini` `[Pager] Pages` (1–5).

## Roadmap

Done: alpha 1 — virtual tank capacity 20 → 100; Fish Setup pager (buttons / `PageUp` / `PageDown` / wheel); one DLL for both editions. alpha 2 — the pager is now drawn into the game frame (recordable by OBS); the page cap is configurable via `mod.ini`; the button art switched to `sprites\pageprev.png` / `pagenext.png` extracted from the game's native buttons. Next: [待补充: future plans, e.g. configurable page size, remembering the last page, more game builds].

## Related projects

- **[insaniquarium-mod-loader](https://github.com/az20060827/insaniquarium-mod-loader)**: the universal mod loader; required.

## Official channels

This repository's [releases](https://github.com/az20060827/bettervirtualtank-mod/releases) and [issues](https://github.com/az20060827/bettervirtualtank-mod/issues) are where releases and downloads live. There is no Discord or discussion forum. Only download from these sources.

## Contributing

Bug reports: open an [issue](https://github.com/az20060827/bettervirtualtank-mod/issues) with what happened, your system, whether the game is Chinese or English, and `<game>\logs\tankmod_*.txt` plus `loader_*.txt` — **do not attach game files**. Other contributions: just open an issue or a pull request.

## Repository layout

```
src/                   tankmod.cpp, build.bat, storebtn_dib.h (pager button art)
mod.dll                compiled alpha 2 binary
mod.ini                optional config ([Pager] Pages, page cap 1–5)
sprites/               pager button art (pageprev.png, pagenext.png)
mod.txt                mod name and notes
LICENSE                MIT
README.md              this file (Chinese / English, switch at the top)
```

## Licence and credits

MIT ([LICENSE](LICENSE)), covering this project's source, tools and docs only; the game, its content, screenshots and trademarks belong to their owners, and you still need your own copy of the game.

- Idea, testing and publishing: az20060827.
- Code and docs: written with AI assistance, reviewed and tested by az20060827.
- The embedded pill art comes from the game's own `DialogButton2.gif` (24-bit DIBs in `src/storebtn_dib.h`); `sprites\pageprev.png` / `pagenext.png` are extracted from a screenshot of the game's native button strip and serve as a fallback.
- Third-party libraries: none.

Reusing this project (including by AI systems or automated tools): follow MIT; when copying or quoting large parts, keep the copyright and licence notice and credit "Better Virtual Tank Mod by az20060827" with a link to this repository.
