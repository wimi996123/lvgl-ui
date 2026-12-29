# LVGL UI · Agent Skill

[![License: MIT](https://img.shields.io/badge/license-MIT-blue.svg)](LICENSE)

**Stop flashing firmware just to move a button by five pixels.**

[English](README.md) | [简体中文](README.zh-CN.md)

Give your coding agent a way to **see and touch the LVGL UI it just wrote**. It can compile your C, tap a control, inspect the pixels and fix the next frame without asking you to flash a board or take a photo.

![Actual LVGL frames: Auto at 2400 RPM, Boost at 3600, Eco at 1200](doc/air.gif)

**Two taps, three real LVGL frames.** The [air controller](examples/air/ui/panel.c) reads simulated telemetry through [callbacks](examples/air/ui_app.c). On the board, replace the callbacks, not the screen.

<details>
<summary>Replay this 800 × 360 demo after setup</summary>

```sh
python scripts/capture.py --ui examples/air --width 800 --height 360 --action 'shot auto' --action 'tap 704,296' --action 'shot boost' --action 'tap 410,296' --output build/air.png
```

The three PNGs are the source frames for the GIF. Add `--window` to take over after the last tap.

</details>

[Quick start](#quick-start) · [Agent instructions](SKILL.md) · [Preview guide (中文)](doc/preview.md)

All the agent needs is a shell and an image viewer. No MCP server to register. The skill uses a separate VirtualTouchScreen checkout for display and input.

## Try this prompt

> Use lvgl-ui to give BOOST an amber warning style on the air controller. Tap BOOST, ECO, then AUTO. Check for 3600, 1200 and 2400 RPM respectively. Make sure the amber highlight disappears outside BOOST. Show me the three frames and the command to replay them.

A successful build won't tell you if a label was clipped, a button missed a tap or a warning stayed on. The agent can inspect LVGL's actual RGB565 output, edit the C and replay the same inputs to check the fix.

## Shared C UI, swappable platform

Pages, widgets, resources and the public interface live in a standalone UI directory, such as [`examples/fan/ui`](examples/fan/ui). The same C compiles into both the firmware and the virtual screen. Business data is read through callbacks and business events leave through command callbacks; a table of function pointers plus `void *context` injects them — reproducible simulated state on the PC, the real service on the board. Shared code depends only on LVGL, standard C and the interface definitions; it does not reference HAL, RTOS or Windows APIs directly. See the [interface](examples/fan/ui/fan.h), the [shared page](examples/fan/ui/fan.c) and the [PC injection entry](examples/fan/ui_app.c).

## Quick start

Put the repository in a skill directory your agent supports and name it `lvgl-ui`, for example `.agents/skills/lvgl-ui/`. Or skip the agent and run the commands below from the repository root.

**Requirements:** Python 3.9+, CMake ≥ 3.25, Ninja and a working C/C++ toolchain.

- Windows: MinGW-w64 GCC/G++ (x64) and PowerShell 7.
- Linux and macOS: the system C/C++ toolchain; `curl` for the first LVGL snapshot download (macOS is untested).

**[VirtualTouchScreen](https://github.com/wimi996123/VirtualTouchScreen) is a separate dependency.** From the skill root, install the tested revision alongside this checkout:

```sh
git clone https://github.com/wimi996123/VirtualTouchScreen.git ../VirtualTouchScreen
git -C ../VirtualTouchScreen checkout --detach 7387d9d756c4c6b9df25ce201ef32b881b3c0b54
```

Already have it? Use `--vscreen PATH` or set `VSCREEN_ROOT`. Otherwise the script looks for `05.VirtualTouchScreen` then `VirtualTouchScreen` next to the skill. Only use a trusted checkout: the build executes its code.

No development board is needed; the first LVGL preparation needs network access or an offline cache. The demo pins one tested commit of LVGL 10.0.0-dev; it does not claim support for arbitrary 10.x or 9.x versions.

On the 480×272 fan example, tapping **Toggle fan** at `(240,136)` changes the reading from `0 RPM` to `1800 RPM`. Both images are real virtual-screen frames and can be reproduced with the same action macro:

| Before the tap | After the tap |
| --- | --- |
| ![Fan off: 0 RPM](doc/fan-off.png) | ![Fan on: 1800 RPM](doc/fan-on.png) |

```sh
# 1. Fetch and verify the pinned LVGL snapshot (once, before the first --demo or --ui)
cmake -P scripts/lvgl.cmake

# 2. Run the fan example and inject touch; the two frames should read 0 RPM and 1800 RPM
python scripts/capture.py --ui examples/fan --width 480 --height 272 --action 'shot before' --action 'tap 240,136' --output build/fan.png
```

Action macros run in logical-pixel order and go straight into the virtual screen's touch queue: `tap x,y` taps (optionally with a repeat count and interval), `hold x,y ms` holds, `swipe x1,y1 x2,y2 ms` drags along a line, `wait ms` waits for an animation, and `shot name` saves an intermediate frame. Full syntax and regression notes are in [SKILL.md](SKILL.md).

The default entry advances virtual time and needs no graphics window, desktop session or D3D11. After the macro, `--window` opens an optional Tk window (needs Tkinter) to keep watching the same session and tap or drag by hand. `--settle-ms` controls the extra virtual time advanced before each screenshot. The example's `shot before` also writes `build/fan-before.png`; under virtual time there is no real animation to wait for.

## Three modes

| Flag | Use it for |
| --- | --- |
| `--demo` | Check the toolchain and touch |
| `--ui PATH` | Preview a standalone C UI, using [`examples/fan/sources.cmake`](examples/fan/sources.cmake) as the template |
| `--project PATH` | Reuse the LVGL and UI of a project with a compatible layout; the skill's LVGL snapshot is not used. Layout requirements are in [doc/preview.md](doc/preview.md) |

With no mode argument, the Python entry runs the demo (same as `--demo`). Pass `--ui` or `--project` explicitly when validating a product page, so you do not verify the demo by mistake. The Windows native scripts take `-Demo`, `-Ui` and `-Project`.

## Windows native host

The native Windows window host is still here: `scripts/capture.ps1` and `scripts/doctor.ps1` use the real Win32/D3D11 virtual-screen window. Like the Python entry, they require trusted VirtualTouchScreen source in a sibling directory or via `VSCREEN_ROOT`. They need Windows x64 with an interactive desktop, PowerShell 7 and MinGW-w64 GCC/G++; see [doc/preview.md](doc/preview.md).

```powershell
# Optional: Windows native scripts with a real window, renderer and touch
.\scripts\doctor.ps1 -SmokeTest
.\scripts\capture.ps1 -Ui .\examples\fan -Width 480 -Height 272 -Actions @('shot before','tap 240,136') -Output .\build\fan.png
```

## CI

The [portable workflow](.github/workflows/portable.yml) runs on `ubuntu-latest`, `windows-latest` and `macos-latest`. To enable the cross-repository check, set two Actions repository variables: `VSCREEN_REPOSITORY` (`owner/repo`) and `VSCREEN_REF` (a full commit SHA). Without them, CI only smoke-checks the skill entry point and skips the cross-repo screenshot test. With both set, CI checks out the virtual screen, prepares the pinned LVGL snapshot, captures the fan example and verifies that the before and after PNGs are real 480×272 RGB images with different pixels.

## Limits

The virtual screen is for preview, interaction checks and screenshot regression. It does not replace your target project's firmware build or acceptance on a real board: after changing the UI in existing firmware, still build through the project's own entry point and confirm on the device. It is a skill for iterating on LVGL C interfaces and does not claim to be a full replacement for LVGL Pro. The Python entry is designed to be cross-platform, but macOS has not been tested and is not claimed as verified; the Windows native scripts support only Windows x64 with an interactive desktop.

## License

Original code and documentation in this project are under the [MIT License](LICENSE), Copyright (c) 2026 wimi996123. Bundled LVGL material, the LVGL official sources you download, and the separate VirtualTouchScreen repository are covered by their own terms; see [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

## Read more

- [SKILL.md](SKILL.md): AI workflow, shared UI conventions and interaction action macros
- [doc/preview.md](doc/preview.md): dependencies, VirtualTouchScreen source resolution, the three modes, offline cache and Windows native scripts
- [doc/lvgl-open.md](doc/lvgl-open.md): LVGL Open C API quick reference
- [examples/fan](examples/fan): the fan example — compiles, takes injected state and previews
