# LVGL Open C 开发速查

本目录收录 LVGL Open 10.0.0-dev 快照中与界面实现、交互和样式相关的资料。应用的 API 和配置以目标工程带入编译的 LVGL 头文件和 `lv_conf.h` 为准。

## 需要什么就查什么

| 问题 | 本地资料 |
| --- | --- |
| 创建屏幕和控件、样式、事件的基本顺序 | [入门](guide/learn_the_basics.md)、[按钮计数示例](examples/lv_example_get_started_button.c) |
| 样图中横排、纵排、卡片或跨列对齐 | [Flex](guide/flex.md)、[Grid](guide/grid.md) |
| 背景、边框、主题与按下态 | [本地样式](guide/local_styles.md)、[部件和状态示例](examples/lv_example_style_parts_states.c) |
| 点击、值变化、冒泡以及页面生命周期 | [事件](guide/events.md)、[屏幕](guide/screens.md) |
| 字体选项、字形覆盖、版本迁移 | [字体](guide/fonts.md)、[Label](guide/label.md)、[v10 迁移](guide/migration-v10.md) |
| 官方 AI 审查规则与 C 源码规则 | [Copilot 审查规则](review/copilot-instructions.md)、[C 源码审查规则](review/c-code.instructions.md) |

## 应用层怎么用

- 优先从带版本的公开头文件 `include/lvgl/` 查签名，再读同版本 C 示例。用当前头文件确认创建函数、状态枚举和返回类型，按 `lv_conf.h` 核对控件、布局和字体。旧版本示例用于理解意图。
- 沿用已初始化的显示、输入设备和时钟。画面按父子控件组织。重复排列用 Flex，明确列行关系用 Grid。样图背景、字体和交互态可用本地样式或可复用样式。可见背景同时设置颜色和不透明度，状态选择器用对应部件与状态。
- 用 `lv_obj_add_event_cb()` 挂接合适的事件，把对象或调用上下文通过 `user_data` 传入。共享样式、回调上下文和字体资源的生命周期要覆盖使用方。页面释放时配套处理仍引用页面的定时器、观察者或异步回调。
- 官方 AI 审查规则里，内存所有权、边界检查、分配失败、可恢复错误和高频路径开销适用于本项目。首次创建页面时分配所需资源，频繁更新优先复用控件和缓冲。应用代码沿用模板 Allman 与模块约定。库内部的参数检查宏、全局状态与提交流程由 LVGL 本体维护。
- 验收检查同一 UI 源码在目标分辨率的真实渲染。看 PNG 的文字、色块、位置和状态变化。RGB565 颜色存在量化，需要精确测色时根据格式选择容差。中文或特殊符号以实际字形显示、长文本换行和边界截图为证据。

官方指南从 MDX 整理为可直接读取的 Markdown，内嵌演示链接指向随附的 C 文件。示例保留核心实现，头文件入口使用 `lvgl.h`。审查规则保留上游内容，仅在阅读和代码审查时参考。上游项目路径标在各文件内，文档和示例遵循随附的 [LVGL MIT 许可证](LICENCE.txt)。
