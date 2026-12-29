# 第三方组件与许可声明

本项目原创代码和文档采用 [MIT License](LICENSE)。随附的第三方资料和外部依赖仍遵循各自的许可，本声明不替代原始许可文本。

## 随附的 LVGL 文档、审查指南与 C 示例

- 位置：[doc/guide](doc/guide)、[doc/review](doc/review)、[doc/examples](doc/examples)。
- 来源：取自 [LVGL 官方仓库](https://github.com/lvgl/lvgl) 的 LVGL Open 10.0.0-dev 快照。原资料未记录确切提交，不应视为与下方预览依赖来自同一次提交。指南由上游 MDX 整理为 Markdown；C 示例改编自上游示例，保留核心实现，头文件入口改为 `lvgl.h`；审查指南保留上游内容，供阅读和代码审查参考。各文件开头均标注其上游路径。
- 许可：随附 [LVGL MIT 许可](doc/LICENCE.txt)（Copyright (c) 2025 LVGL Kft）为许可入口；整理与使用说明见 [lvgl-open.md](doc/lvgl-open.md)。

## VirtualTouchScreen 独立仓库（外部依赖，不随本仓库分发）

- 虚拟屏内核、原生 Windows 宿主、触摸与帧传输、SDK、着色器和其第三方依赖来自独立的 VirtualTouchScreen 仓库；本仓库不随附这些源码或二进制，也不复制其内容。
- 本仓库 `runtime/` 只保留 LVGL 侧的移植层与程序入口（如 `lvgl_port.c`、`portable_main.c`、`preview_main.c` 和演示配置），通过 VirtualTouchScreen 提供的接口对接屏幕。虚拟屏源码由使用者在构建时按 [preview.md](doc/preview.md) 的规则从同级目录或 `VSCREEN_ROOT` 提供，Python 入口也可用 `--vscreen PATH` 指定；只使用可信来源。
- VirtualTouchScreen 及其 Windows 宿主中的第三方组件（含 nlohmann/json 3.11.3）由该独立仓库自行记录、随附许可并分发；本仓库不随附 nlohmann/json，相关许可与声明以 VirtualTouchScreen 仓库为准。其自研部分的许可同样由该仓库的声明确定，本文件不作认定。

## LVGL 官方源码（使用者自行下载，非本仓库分发）

- [scripts/lvgl.cmake](scripts/lvgl.cmake) 锁定 LVGL 官方仓库固定提交 `2d4f6d437706e2033b07379863cac0b8e07068af`。使用者运行 `cmake -P scripts/lvgl.cmake` 时，才从官方仓库下载该提交的 ZIP 并校验 SHA-256；源码缓存位于 `build/`，不纳入版本库或本仓库分发。详见 [preview.md](doc/preview.md)。
- 该提交的第三方组件、字体及分发要求以官方 [COPYRIGHTS.md](https://github.com/lvgl/lvgl/blob/2d4f6d437706e2033b07379863cac0b8e07068af/COPYRIGHTS.md) 为准。再分发下载的源码、随附字体、MPL-2.0 的 FrogFS 等第三方组件，或编译得到的二进制文件时，须对照该文件及各组件许可独立审核；不能仅凭 LVGL 的 MIT 许可判断。目标工程所用 LVGL 版本、配置和字体可能不同，最终以目标工程及其实际分发内容为准。
