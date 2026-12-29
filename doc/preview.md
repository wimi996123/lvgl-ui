# 预览与依赖

本技能默认用跨平台的 `scripts/capture.py` 驱动虚拟屏：在虚拟时间、无窗口下渲染 LVGL、注入触摸并保存实帧，不需要 D3D11。Windows 原生 `scripts/capture.ps1` 与 `scripts/doctor.ps1` 仍保留，使用真实的 Win32/D3D11 窗口宿主。

## 依赖

- 默认入口：Python 3.9+、CMake ≥ 3.25、Ninja、可用的 C/C++ 工具链。
- Windows：MinGW-w64 GCC/G++（x64）与 PowerShell 7。
- Linux、macOS：系统 C/C++ 工具链；首次获取 LVGL 快照时用 `curl` 下载（macOS 未做实测）。
- 请只加载可信项目：CMake 会执行所选目录的构建脚本，随后编译并运行本机程序。`--project`、`--ui` 与虚拟屏源码都应来自可信来源。

## 虚拟屏源码（独立仓库，不随本仓库分发）

虚拟屏内核和原生 Windows 宿主来自独立的 VirtualTouchScreen 仓库。本仓库只保留 LVGL 侧适配（`runtime/` 中的 LVGL 移植层与程序入口）、构建脚本和文档，不随附虚拟屏的源码、二进制或第三方依赖副本。

Python 入口按以下优先级定位 VirtualTouchScreen 源码，只使用可信来源：

1. `--vscreen PATH`（显式指定，优先级最高）
2. 环境变量 `VSCREEN_ROOT`
3. 本仓库同级的 `05.VirtualTouchScreen`
4. 本仓库同级的 `VirtualTouchScreen`

Windows 原生脚本不提供 `--vscreen`，只接受同级仓库或 `VSCREEN_ROOT`。不要从不可信来源获取虚拟屏源码；本仓库不记录其下载地址，也不代发副本。

## 首次准备 LVGL（仅 --demo / --ui）

在技能根运行 `cmake -P scripts/lvgl.cmake`。脚本从 [LVGL 官方仓库](https://github.com/lvgl/lvgl/tree/2d4f6d437706e2033b07379863cac0b8e07068af) 下载固定提交的 ZIP（约 117 MiB），校验 SHA-256 后提取构建所需文件。Windows 用 PowerShell 7 下载，Linux、macOS 用 `curl`。预览命令本身不下载依赖。

离线机器：只复制已校验的 `build/deps/lvgl-2d4f6d437706e2033b07379863cac0b8e07068af.zip` 到新技能目录的同一相对位置，再运行同一条准备命令。不要复制其他机器的 CMake 构建目录。若校验失败，核对来源与归档是否变化，不要跳过校验。升级时须一起更新提交和摘要并重跑交互示例。

## Python 入口（默认，跨平台）

```sh
python scripts/capture.py --demo --width 480 --height 272 \
    --action 'shot before' --action 'tap 240,136' --output build/demo.png
```

对比 `demo-before.png` 和 `demo.png`：蓝色 Tap to toggle 应切换到红色 Preview active。常规参数：

- `--demo`、`--ui PATH`、`--project PATH`：三选一，见下节；省略模式参数时默认运行演示（等同 `--demo`）。
- `--width N --height N`：逻辑分辨率，范围 16..4096，默认 800×480，格式为 RGB565。
- `--action '...'`：可重复，按出现顺序执行；动作语法见[技能说明](../SKILL.md)。
- `--output PATH`：最后一帧保存为 PNG（必须以 `.png` 结尾），默认 `build/preview.png`；`shot 名称` 的中间帧保存为同目录下 `<输出名>-<名称>.png`。
- `--settle-ms N`：每次截图前额外推进的虚拟时间（毫秒），范围 0..30000，默认 150。
- `--window`：动作宏执行并保存完截图后，打开 Tk 交互窗口继续实时显示同一会话并接受鼠标点按、拖动，关闭窗口后结束；需要 Tkinter，缺少时请安装带 Tk 的解释器（如 Debian/Ubuntu 的 `python3-tk`）。省略时完全无窗口：虚拟时间推进动作与动画，不需要桌面会话或 D3D11。
- `--vscreen PATH`：显式指定 VirtualTouchScreen 检出根目录（或其 `tools/vscreen.py`），优先级高于 `VSCREEN_ROOT` 和同级目录。

脚本把同一套路径对应的构建产物放在技能根的 `build/portable-<平台>-<哈希>/`，输入不变时复用。每次调用都会新建会话，应用进程和临时目录在结束后清理，连续操作要写在同一个动作序列中。失败时脚本会显示出错的命令、退出码和应用的 stderr 摘要。

## 选择一种输入

- `--demo`：验证工具链和触摸。默认分辨率 800×480，格式 RGB565。
- `--ui examples/fan`：以[风扇示例](../examples/fan/sources.cmake)为模板。目录内放 `ui_app.h`，声明 `bool UiApp_Init(void)`，并用 `sources.cmake` 设置 `ui_sources`，文件路径基于 `${CMAKE_CURRENT_LIST_DIR}`。使用随附的 [lv_conf.h](../runtime/demo/lv_conf.h)。
- `--project ./path/to/firmware`：只适用于兼容布局。`Core/Ui/` 提供上述 UI 入口和清单；`Core/Lib/LibPort/Lvgl/sources.cmake` 设置 `lvgl_sources` 和 `lvgl_include_dirs`，同目录提供与预览入口匹配的 `lvgl_port.c` 和 [接口](../runtime/demo/lvgl_port.h)。此模式不使用随附 LVGL 快照。其他工程可单独建 PC 适配目录引用共享文件，不要复制页面逻辑。

验收业务页面请显式传 `--ui` 或 `--project`，避免错验演示。

## Windows 原生脚本

`scripts/capture.ps1` 与 `scripts/doctor.ps1` 仍在，保留原有 Win32/D3D11 窗口宿主、真实触摸、WARP 回退和 PowerShell 参数：

```powershell
.\scripts\capture.ps1 -Ui .\examples\fan -Width 480 -Height 272 `
    -Actions @('shot before', 'tap 240,136') -Output .\build\fan.png
.\scripts\doctor.ps1 -SmokeTest
```

要求 Windows x64 交互式桌面、PowerShell 7、CMake ≥ 3.25、Ninja、MinGW-w64 GCC（含 g++），以及 `d3d11.dll`、`d3dcompiler_47.dll`、`dxgi.dll`。必须先有可信的 VirtualTouchScreen 源码放在本仓库同级（`05.VirtualTouchScreen` 或 `VirtualTouchScreen`），或用 `VSCREEN_ROOT` 指向它。`-Demo`、`-Ui`、`-Project` 选择输入，`-Width`、`-Height`、`-Tap`、`-Actions`、`-SettleMs`、`-Output` 行为不变。省略模式时会尝试识别当前目录或唯一匹配的固件子工程，找不到时回退到演示；验收业务页面请显式传参。

若已有 VirtualTouchScreen 会话，先自行结束该会话。每次调用都会新建会话，连续操作要写在同一个动作数组中。若启动失败，检查报错指向的 `build/capture-*/` 中的进程日志和状态。`-SmokeTest` 实跑一遍窗口、渲染与触摸，前后两帧不同才算通过。

## 源码与许可

- 本仓库 `runtime/` 只保留 LVGL 侧适配：移植层、程序入口和演示配置（[lvgl_port.c](../runtime/demo/lvgl_port.c)、[portable_main.c](../runtime/portable_main.c)、[preview_main.c](../runtime/preview_main.c) 等）。
- VirtualTouchScreen 是独立仓库，其自研部分与第三方组件（含 nlohmann/json）的来源、许可和分发要求由该仓库自行记录；本仓库不随附副本，也不在此重复声明。
- LVGL Open 10.0.0-dev 由[准备脚本](../scripts/lvgl.cmake)锁定，缓存不进版本库。第三方组件、字体和分发要求见[版权说明](../THIRD_PARTY_NOTICES.md)。
- [LVGL 文档与示例说明](lvgl-open.md)及 [LVGL 许可](LICENCE.txt)。目标工程与快照版本、字体和配置可能不同，最终以目标工程编译和实板效果为准。
