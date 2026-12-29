# LVGL UI · AI 开发技能

[![License: MIT](https://img.shields.io/badge/license-MIT-blue.svg)](LICENSE)

**按钮挪五个像素，犯不着烧一遍固件。**

[English](README.md) | 简体中文

让 AI **看见自己写的 LVGL 界面，还能动手点**。它在电脑上编译 C 代码、操作控件、对照截图修正界面。你不用每改一次就烧板、拍照、再把照片发回去。

![真实 LVGL 画面：自动 2400 转、强风 3600 转、节能 1200 转](doc/air.gif)

**两次点按，三张 LVGL 实帧。** [空气控制面板](examples/air/ui/panel.c)通过[回调](examples/air/ui_app.c)读取模拟数据。上板时，把数据和控制回调换成真实服务，页面代码照用。

<details>
<summary>环境配好后，复现上面这组 800 × 360 的画面</summary>

```sh
python scripts/capture.py --ui examples/air --width 800 --height 360 --action 'shot auto' --action 'tap 704,296' --action 'shot boost' --action 'tap 410,296' --output build/air.png
```

动图由这条命令生成的三张 PNG 合成。加上 `--window`，最后一次点按后就能接着手动操作。

</details>

[快速开始](#快速开始) · [技能入口](SKILL.md) · [预览指南](doc/preview.md)

能跑命令、能看图的 Agent 就能使用，不用注册 MCP 服务。屏幕和触摸由独立的 VirtualTouchScreen 仓库提供。

## 试着把这句话交给 Agent

> 用 lvgl-ui 把空气控制面板的 BOOST 模式改成橙色警示样式。依次点 BOOST、ECO，再回到 AUTO。确认读数分别是 3600、1200、2400 RPM，其他模式不要残留橙色。给我三张实帧和能复现的命令。

编译通过只能证明代码能构建。把 RGB565 实帧交给 Agent，它才能看到文字有没有截断、按钮有没有响应、切回默认状态后有没有残留。改完再跑同一组动作，就能复查。

## 共享 C 界面，平台可替换

页面、控件、资源与对外接口放在独立 UI 目录（如 [`examples/fan/ui`](examples/fan/ui)），同一份 C 既编译进固件也编译进虚拟屏。业务数据通过读取回调取得，业务事件通过命令回调发出；用函数指针表加 `void *context` 注入——PC 注入可复现的模拟状态，板端注入实际服务。共享代码只依赖 LVGL、标准 C 和接口定义，不直接引用 HAL、RTOS 或 Windows API。参见[接口](examples/fan/ui/fan.h)、[共享页面](examples/fan/ui/fan.c)与 [PC 注入入口](examples/fan/ui_app.c)。

## 快速开始

把仓库放进 Agent 支持的技能目录，命名为 `lvgl-ui`，例如 `.agents/skills/lvgl-ui/`。也可以不用 Agent，直接在仓库根目录运行下面的命令。

**环境要求：** Python 3.9+、CMake ≥ 3.25、Ninja、可用的 C/C++ 工具链。

- Windows：MinGW-w64 GCC/G++（x64）与 PowerShell 7。
- Linux、macOS：系统 C/C++ 工具链；首次下载 LVGL 快照用 `curl`（macOS 未做实测）。

**[VirtualTouchScreen](https://github.com/wimi996123/VirtualTouchScreen) 是独立依赖。** 在技能根目录运行以下命令，将实测版本放到同级目录：

```sh
git clone https://github.com/wimi996123/VirtualTouchScreen.git ../VirtualTouchScreen
git -C ../VirtualTouchScreen checkout --detach 7387d9d756c4c6b9df25ce201ef32b881b3c0b54
```

已有源码可用 `--vscreen PATH` 或环境变量 `VSCREEN_ROOT` 指定。否则脚本依次查找同级的 `05.VirtualTouchScreen`、`VirtualTouchScreen`。请只使用可信源码，构建过程会运行该目录里的代码。

不需要开发板；首次准备 LVGL 需要联网或离线缓存。演示锁定 LVGL 10.0.0-dev 的一个实测提交，不代表支持任意 10.x 或 9.x。

480×272 的风扇示例上，点按 `(240,136)` 的 **Toggle fan**，读数从 `0 RPM` 变成 `1800 RPM`。两张图都是虚拟屏实帧，可用同一条动作宏复现：

| 点按前 | 点按后 |
| --- | --- |
| ![风扇关闭：0 RPM](doc/fan-off.png) | ![风扇开启：1800 RPM](doc/fan-on.png) |

```sh
# 1. 获取并校验锁定的 LVGL 快照（首次使用 --demo / --ui 前）
cmake -P scripts/lvgl.cmake

# 2. 跑示例并注入触摸，前后两帧应分别显示 0 RPM 与 1800 RPM
python scripts/capture.py --ui examples/fan --width 480 --height 272 --action 'shot before' --action 'tap 240,136' --output build/fan.png
```

动作宏按逻辑像素顺序执行，直接走虚拟屏的触摸队列：`tap x,y` 点按（可加次数与间隔）、`hold x,y ms` 长按、`swipe x1,y1 x2,y2 ms` 滑动、`wait ms` 等待动画、`shot 名称` 保存中间帧。完整语法与回归要点见 [SKILL.md](SKILL.md)。

默认以虚拟时间推进，不需要图形窗口、桌面会话或 D3D11。动作宏执行完后需要实时查看画面或手动点按，可加 `--window` 打开可选的 Tk 窗口（需要 Tkinter）。`--settle-ms` 控制每次截图前额外推进的虚拟时间。示例的 `shot before` 会另存 `build/fan-before.png`；虚拟时间下无需等待真实动画。

## 三种接入方式

| 方式 | 用途 |
| --- | --- |
| `--demo` | 验证工具链和触摸 |
| `--ui PATH` | 预览独立 C 界面，以 [`examples/fan/sources.cmake`](examples/fan/sources.cmake) 为模板 |
| `--project PATH` | 复用兼容布局工程的 LVGL 与 UI，不使用随附 LVGL 快照；布局要求见 [doc/preview.md](doc/preview.md) |

省略模式参数时 Python 入口默认运行演示（等同 `--demo`）。验收业务页面时显式传 `--ui` 或 `--project`，避免误验演示。Windows 原生脚本对应 `-Demo`、`-Ui`、`-Project`。

## Windows 原生路径

Windows 原生窗口宿主仍然保留：`scripts/capture.ps1` 与 `scripts/doctor.ps1` 使用真实的 Win32/D3D11 虚拟屏窗口，同样必须能从同级仓库或 `VSCREEN_ROOT` 找到 VirtualTouchScreen 源码。它们需要 Windows x64 交互式桌面、PowerShell 7、MinGW-w64 GCC/G++，详见 [doc/preview.md](doc/preview.md)。

```powershell
# 可选：Windows 原生脚本，实跑窗口、渲染与触摸
.\scripts\doctor.ps1 -SmokeTest
.\scripts\capture.ps1 -Ui .\examples\fan -Width 480 -Height 272 -Actions @('shot before','tap 240,136') -Output .\build\fan.png
```

## CI

[portable 工作流](.github/workflows/portable.yml) 在 `ubuntu-latest`、`windows-latest`、`macos-latest` 上运行。要启用跨仓库联调，在技能仓库的 Actions Variables 中设置 `VSCREEN_REPOSITORY`（`所有者/仓库名`）和 `VSCREEN_REF`（完整提交 SHA）。未设置时 CI 只检查技能入口，不执行跨仓库截图测试。两项都设置后，CI 会检出虚拟屏、准备锁定的 LVGL 快照、跑风扇示例，并校验点按前后的两张 PNG 都是真实的 480×272 RGB 图像且像素不同。

## 边界

虚拟屏用于预览、交互验证和截图回归，不替代目标工程的固件构建或实板验收；修改已有固件 UI 后，仍需按工程入口构建并在实板上确认。它是面向 LVGL C 界面迭代的技能，不声称全面替代 LVGL Pro。Python 入口按跨平台设计，但 macOS 未做实测，不宣称已在 macOS 验证；Windows 原生脚本仅支持 Windows x64 交互式桌面。

## 许可

本项目原创代码和文档采用 [MIT License](LICENSE)，Copyright (c) 2026 wimi996123。随附的 LVGL 资料、使用者自行下载的 LVGL 官方源码，以及独立 VirtualTouchScreen 仓库的授权说明见 [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md)。

## 继续阅读

- [SKILL.md](SKILL.md)：AI 工作流、共享 UI 约定与交互动作宏
- [doc/preview.md](doc/preview.md)：依赖、虚拟屏仓库解析、三种模式、离线缓存与 Windows 原生脚本
- [doc/lvgl-open.md](doc/lvgl-open.md)：LVGL Open C API 速查
- [examples/fan](examples/fan)：可编译、可注入、可预览的风扇示例
