---
name: lvgl-ui
description: 根据文字提示、样图、界面截图、草图或已有页面开发、重做和验收嵌入式 LVGL 界面。直接编写共享 LVGL C，通过 VirtualTouchScreen 渲染、截图、点按、长按和滑动并自主迭代。适用于屏幕布局、控件、样式、交互和图文对齐。
---

# LVGL 界面与虚拟屏验收

先查目标工程的开发约定、UI 编译入口、LVGL 版本和配置。将页面、控件、资源与对外接口放在独立 UI 目录。共享代码只依赖 LVGL、标准 C 和接口定义，不直接引用 HAL、RTOS、业务单例或 Windows API。

所有业务数据通过读取回调取得，所有业务事件通过命令回调发出。用函数指针表和 `void *context` 注入，PC 注入可复现的模拟状态，板端注入实际服务。回调表和上下文必须比使用它们的控件活得久。异步命令发出不等于执行成功，等真实状态返回后在 LVGL 线程刷新。参见[接口](examples/fan/ui/fan.h)、[共享页面](examples/fan/ui/fan.c)和 [PC 注入入口](examples/fan/ui_app.c)。

遇到不熟悉的控件、事件、样式或版本差异时，查 [LVGL Open C 开发速查](doc/lvgl-open.md)。所需的开源官方文档、AI 审查规则和 C 示例都随技能放在 `doc/`，可以离线查阅。应用时用当前工程的头文件和 `lv_conf.h` 核对接口及功能开关。

## 从要求到画面

1. 从提示和附件提取分辨率、内容、层级、布局、色彩、字体和关键状态。以用户指定尺寸为准，默认 800×480 RGB565。把待比对的要点记下来，例如标题位置、控件间距、文字完整性和按下后的状态。
2. 用 `UiApp_Init()` 接入界面。每个页面或可复用控件按需要使用独立 C 文件，新文件登记在 UI 的 `sources.cmake`，固件与虚拟屏会编译同一份应用。带有历史生成物的工程先检查实际编译入口。业务和平台依赖按项目约定使用函数指针与 `void *pContext` 注入。在 LVGL 所在线程更新界面。
3. 调用[预览入口](scripts/capture.py)构建并驱动虚拟屏，接收 RGB565 实帧并传递触摸。默认在虚拟时间、无窗口下运行，无需 D3D11；`--window` 在动作宏执行完后可选打开 Tk 窗口继续实时查看和手动操作。选 `--project PATH` 复用兼容工程的 LVGL 和 UI，或用 `--ui PATH` 预览独立 C 界面；`--demo`（省略模式时也是它）只验证工具。以下命令从技能根执行，实际验收请替换为目标 UI 路径与控件坐标。

```sh
cmake -P scripts/lvgl.cmake
python scripts/capture.py --ui examples/fan --width 480 --height 272 --action 'shot before' --action 'tap 240,136' --output build/fan.png
```

需要 Python 3.9+、CMake ≥ 3.25、Ninja 与 C/C++ 工具链；Windows 使用 MinGW-w64 GCC/G++（x64）与 PowerShell 7，Linux、macOS 首次获取 LVGL 快照时用 `curl`（macOS 未做实测）。虚拟屏来自独立的 [VirtualTouchScreen 仓库](https://github.com/wimi996123/VirtualTouchScreen/tree/7387d9d756c4c6b9df25ce201ef32b881b3c0b54)，不随技能分发（[安装说明](README.zh-CN.md#快速开始)）：按 `--vscreen PATH`、环境变量 `VSCREEN_ROOT`、同级 `05.VirtualTouchScreen`、同级 `VirtualTouchScreen` 的顺序查找，只使用可信源码。Windows 原生 `scripts/capture.ps1` 与 `scripts/doctor.ps1` 仍保留，必须能从同级仓库或 `VSCREEN_ROOT` 找到它，详见[预览说明](doc/preview.md)。

首次使用 `--demo` 或 `--ui` 前，在技能根运行 `cmake -P scripts/lvgl.cmake` 从官方获取锁定快照，或按[离线说明](doc/preview.md)放置已校验的缓存。`--project` 不需此步骤。

## 交互操作宏

`--action` 可重复，按出现顺序执行。坐标是截图上的逻辑像素，从左上角 `(0,0)` 起算。时间单位为毫秒。宏直接走虚拟屏的触摸队列，窗口缩放和焦点无需参与。每个动作检查坐标在屏内、虚拟屏接受触摸序列后才继续，再按实际截图检查 LVGL 是否响应。

| 操作 | 用法 |
| --- | --- |
| 点按 | `tap 400,420` |
| 连点 | `tap 400,420 3 1000`，连续点三次，每次松手后间隔 1 秒 |
| 长按 | `hold 180,200 800`，保持按下 800 毫秒再释放 |
| 滑动或拖动 | `swipe 680,240 120,240 450`，保持按下沿直线移动，450 毫秒左右在终点释放 |
| 等待动画 | `wait 300` |
| 保存中间画面 | `shot before`，例如输出 `check.png` 时另存 `check-before.png` |

```sh
python scripts/capture.py --ui examples/fan --width 480 --height 272 \
    --action 'shot before' \
    --action 'tap 400,240 3 1000' \
    --action 'shot after-taps' \
    --action 'swipe 680,240 120,240 450' \
    --action 'wait 300' \
    --action 'shot after-swipe' \
    --output build/lvgl-ui/check.png
```

所有步骤共享一次预览运行，最后一帧保存到 `--output`（默认 `build/preview.png`）。`--settle-ms` 是每次截图前额外推进的虚拟时间（默认 150 毫秒）。无窗口时由虚拟时间推进，不等待真实时钟；`--window` 在动作宏执行完后打开可选的 Tk 实时窗口。Windows 原生脚本对应 `-Actions` 数组，并兼容已有 `-Tap '160,220','400,420'` 调用，这组点按会先于 `-Actions` 执行。用点按验证跳页和开关，用长按验证菜单，用滑动验证列表、页面手势和滑块。记录操作坐标、等待时间和实际出现的界面状态，便于按同一宏回归。

## 自主验证

- 用图像查看工具打开实际 PNG，对照用户样图或需求。按分辨率检查边距、层级、位置、文字截断、素材、字号和颜色。发现偏差时回到 C 实现修正并重抓，直到关键项对齐或记录具体差异。
- 有点击、跳页或切换状态的需求时，对照操作前后截图。确认触摸事件到达并检查目标界面变化。可以用确定的预览侧数据验证状态，应用层沿用同一份代码和事件路径。
- 修改已有固件的 UI 后，用目标工程的构建入口检查程序集成。按目标工程约定构建；虚拟屏预览不代替固件构建或实板验收。交付当前截图及验证过的状态，标明哪些反馈来自虚拟屏。实板验收按用户要求另行执行。
