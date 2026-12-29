#!/usr/bin/env python3
"""Build the LVGL preview app and capture it through VirtualTouchScreen.

This is the cross-platform command entry point of the lvgl-ui skill. It uses
only the Python 3.9+ standard library and does three things:

1. Locate a VirtualTouchScreen checkout that provides ``tools/vscreen.py``.
2. Configure and build the portable ``ui_preview`` target with CMake + Ninja
   into ``build/portable-<platform>-<path hash>`` under the skill root.
3. Forward the capture request (app, size, output, actions, settle time and
   optional live window) to VirtualTouchScreen's ``tools/vscreen.py``. Screen
   rendering, touch injection, PNG encoding and action macros all live there;
   this script does not reimplement them and never downloads dependencies.

Run from the skill root, for example:

    python scripts/capture.py --demo --output build/demo.png
    python scripts/capture.py --ui examples/fan --width 480 --height 272 \\
        --action "shot before" --action "tap 240,136" --output build/fan.png

Relative paths given on the command line are resolved against the current
working directory. Exit codes: 0 on success; a non-zero CMake or vscreen.py
exit code is propagated; 2 means invalid arguments or paths; 130 means the
run was interrupted.
"""

import argparse
import hashlib
import os
import re
import shlex
import shutil
import subprocess
import sys
from pathlib import Path

DEFAULT_WIDTH = 800
DEFAULT_HEIGHT = 480
WIDTH_MIN = 16
WIDTH_MAX = 4096
DEFAULT_SETTLE_MS = 150
SETTLE_MIN = 0
SETTLE_MAX = 30000
BUILD_PARALLEL = 6
VS_CANDIDATE_NAMES = ("05.VirtualTouchScreen", "VirtualTouchScreen")
VS_SCRIPT_RELATIVE = Path("tools") / "vscreen.py"

EPILOG = """\
examples:
  python scripts/capture.py --demo --output build/demo.png
  python scripts/capture.py --ui examples/fan --width 480 --height 272 \\
      --action "shot before" --action "tap 240,136" --output build/fan.png
  python scripts/capture.py --project path/to/firmware --vscreen ../VirtualTouchScreen \\
      --action "tap 400,240 3 1000" --action "swipe 680,240 120,240 450" \\
      --settle-ms 200 --output build/firmware.png

The VirtualTouchScreen checkout is found in this order: --vscreen, the
VSCREEN_ROOT environment variable, then the siblings ../05.VirtualTouchScreen
and ../VirtualTouchScreen of the skill root.
"""


def log(message):
    """Write progress and diagnostics to stderr, keeping stdout for tools."""
    print("capture: %s" % message, file=sys.stderr)


def format_command(command):
    if os.name == "nt":
        return subprocess.list2cmdline(command)
    return shlex.join(command)


def run(command, cwd):
    """Run a command inheriting stdio and return a normalized exit code."""
    log("+ %s" % format_command(command))
    try:
        completed = subprocess.run(command, cwd=str(cwd))
    except FileNotFoundError:
        log("command not found: %s" % command[0])
        return 127
    except OSError as exc:
        log("cannot run %s: %s" % (command[0], exc))
        return 1
    except KeyboardInterrupt:
        log("interrupted")
        return 130
    code = completed.returncode
    if code < 0:
        # Killed by signal N (POSIX): report the conventional 128 + N.
        return 128 - code
    return code


def dimension(text):
    try:
        value = int(text)
    except ValueError:
        raise argparse.ArgumentTypeError("expected an integer, got %r" % text)
    if not WIDTH_MIN <= value <= WIDTH_MAX:
        raise argparse.ArgumentTypeError(
            "expected %d..%d, got %d" % (WIDTH_MIN, WIDTH_MAX, value)
        )
    return value


def settle_ms(text):
    try:
        value = int(text)
    except ValueError:
        raise argparse.ArgumentTypeError("expected an integer, got %r" % text)
    if not SETTLE_MIN <= value <= SETTLE_MAX:
        raise argparse.ArgumentTypeError(
            "expected %d..%d, got %d" % (SETTLE_MIN, SETTLE_MAX, value)
        )
    return value


def build_parser():
    parser = argparse.ArgumentParser(
        prog="capture.py",
        description=(
            "Build the LVGL preview app and capture it through VirtualTouchScreen. "
            "Defaults to the bundled demo at 800x480."
        ),
        epilog=EPILOG,
        formatter_class=argparse.RawDescriptionHelpFormatter,
    )
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument(
        "--demo",
        action="store_true",
        help="Preview the bundled demo UI (the default when no mode is given).",
    )
    mode.add_argument(
        "--ui",
        metavar="PATH",
        help="Preview a portable UI directory (ui_app.h + sources.cmake).",
    )
    mode.add_argument(
        "--project",
        metavar="PATH",
        help="Preview a compatible firmware project (Core/Ui + Core/Lib/LibPort/Lvgl).",
    )
    parser.add_argument(
        "--vscreen",
        metavar="PATH",
        help=(
            "VirtualTouchScreen checkout root (or its tools/vscreen.py). "
            "Takes priority over VSCREEN_ROOT and the sibling checkout lookup."
        ),
    )
    parser.add_argument(
        "--width",
        type=dimension,
        default=DEFAULT_WIDTH,
        metavar="PIXELS",
        help="Logical screen width, %d..%d (default: %d)."
        % (WIDTH_MIN, WIDTH_MAX, DEFAULT_WIDTH),
    )
    parser.add_argument(
        "--height",
        type=dimension,
        default=DEFAULT_HEIGHT,
        metavar="PIXELS",
        help="Logical screen height, %d..%d (default: %d)."
        % (WIDTH_MIN, WIDTH_MAX, DEFAULT_HEIGHT),
    )
    parser.add_argument(
        "--action",
        action="append",
        default=None,
        metavar="MACRO",
        help=(
            "Action macro forwarded to vscreen.py in order, e.g. 'shot before', "
            "'tap 240,136', 'hold 180,200 800', 'swipe 680,240 120,240 450', "
            "'wait 300'. Repeatable; validated by vscreen.py."
        ),
    )
    parser.add_argument(
        "--output",
        metavar="PATH",
        help=(
            "Output PNG path (must end in .png). Relative paths resolve against "
            "the current directory. Default: build/preview.png under the skill root."
        ),
    )
    parser.add_argument(
        "--window",
        action="store_true",
        help="Forward --window to open VirtualTouchScreen's interactive live window.",
    )
    parser.add_argument(
        "--settle-ms",
        type=settle_ms,
        default=DEFAULT_SETTLE_MS,
        metavar="MS",
        help=(
            "Settle delay in milliseconds before each screenshot, %d..%d "
            "(default: %d)." % (SETTLE_MIN, SETTLE_MAX, DEFAULT_SETTLE_MS)
        ),
    )
    return parser


def resolve_input_dir(text, label):
    """Resolve an existing input directory; return (path, error_message)."""
    candidate = Path(text).expanduser()
    try:
        resolved = candidate.resolve(strict=True)
    except OSError:
        return None, "%s directory does not exist: %s" % (label, candidate)
    if not resolved.is_dir():
        return None, "%s is not a directory: %s" % (label, resolved)
    return resolved, None


def check_vscreen(candidate, label):
    """Validate one VirtualTouchScreen candidate.

    Returns (root, script, error). An error is reported only when ``label`` is
    not None; sibling lookups pass label=None and treat a miss as "not here".
    """
    try:
        resolved = candidate.resolve(strict=True)
    except OSError:
        if label is None:
            return None, None, None
        return None, None, "%s does not exist: %s" % (label, candidate)

    if resolved.is_file():
        script = resolved
        if script.name != "vscreen.py":
            if label is None:
                return None, None, None
            return None, None, (
                "%s must point to a VirtualTouchScreen checkout or its "
                "tools/vscreen.py: %s" % (label, candidate)
            )
    elif resolved.is_dir():
        script = resolved / VS_SCRIPT_RELATIVE
        # Also accept being pointed straight at the tools directory.
        if not script.is_file() and resolved.name == "tools":
            direct = resolved / "vscreen.py"
            if direct.is_file():
                script = direct
    else:
        if label is None:
            return None, None, None
        return None, None, (
            "%s is not a VirtualTouchScreen checkout directory: %s" % (label, candidate)
        )

    if not script.is_file():
        if label is None:
            return None, None, None
        return None, None, (
            "%s is not a VirtualTouchScreen checkout: tools/vscreen.py not found "
            "in %s" % (label, resolved)
        )

    script = script.resolve()
    # script is <root>/tools/vscreen.py
    return script.parent.parent, script, None


def find_vscreen(skill_root, explicit):
    """Locate tools/vscreen.py: --vscreen > VSCREEN_ROOT > sibling checkout."""
    if explicit is not None:
        label = "--vscreen"
        raw = explicit
    else:
        env = os.environ.get("VSCREEN_ROOT", "").strip()
        if env:
            label = "VSCREEN_ROOT"
            raw = env
        else:
            label = None
            raw = None

    if raw is not None:
        root, script, error = check_vscreen(Path(raw).expanduser(), label)
        if error:
            return None, None, error
        return root, script, None

    parent = skill_root.parent
    tried = []
    for name in VS_CANDIDATE_NAMES:
        candidate = parent / name
        tried.append(str(candidate))
        root, script, _ = check_vscreen(candidate, None)
        if root is not None:
            return root, script, None
    return None, None, (
        "VirtualTouchScreen checkout not found. Pass --vscreen DIR, set "
        "VSCREEN_ROOT, or place a checkout next to this skill (tried: %s). "
        "A checkout must contain tools/vscreen.py." % ", ".join(tried)
    )


def platform_name():
    if sys.platform.startswith("win"):
        return "windows"
    if sys.platform == "darwin":
        return "macos"
    if sys.platform.startswith("linux"):
        return "linux"
    cleaned = re.sub(r"[^a-z0-9]+", "-", sys.platform.lower()).strip("-")
    return cleaned or "unknown"


def build_directory(skill_root, runtime_dir, vscreen_root, ui_root, firmware_root):
    """Return build/portable-<platform>-<path hash> for this exact input set."""
    identity = "\n".join(
        (
            "runtime=%s" % runtime_dir,
            "vscreen=%s" % vscreen_root,
            "ui=%s" % (ui_root if ui_root is not None else ""),
            "firmware=%s" % (firmware_root if firmware_root is not None else ""),
        )
    )
    digest = hashlib.sha256(identity.encode("utf-8")).hexdigest()[:16]
    return skill_root / "build" / ("portable-%s-%s" % (platform_name(), digest))


def missing_tools():
    required = ["cmake", "ninja"]
    if os.name == "nt":
        # The portable Windows build pins the MinGW-w64 GCC toolchain.
        required.extend(["gcc", "g++"])
    return [tool for tool in required if shutil.which(tool) is None]


def find_preview_binary(build_dir):
    if os.name == "nt":
        names = ["ui_preview.exe", "ui_preview"]
    else:
        names = ["ui_preview", "ui_preview.exe"]
    for name in names:
        candidate = build_dir / "bin" / name
        if candidate.is_file():
            return candidate.resolve()
    return None


def main(argv=None):
    args = build_parser().parse_args(argv)

    skill_root = Path(__file__).resolve().parent.parent
    runtime_dir = (skill_root / "runtime").resolve()
    if not runtime_dir.is_dir():
        log("skill runtime directory is missing: %s" % runtime_dir)
        return 1

    # ---- input selection -------------------------------------------------
    ui_root = None
    firmware_root = None
    if args.ui is not None:
        ui_root, error = resolve_input_dir(args.ui, "--ui")
        if error:
            log(error)
            return 2
    if args.project is not None:
        firmware_root, error = resolve_input_dir(args.project, "--project")
        if error:
            log(error)
            return 2
    # --demo or no mode at all both mean the bundled demo (no UI/FIRMWARE root).

    # ---- output path -----------------------------------------------------
    if args.output is not None:
        output = Path(args.output).expanduser()
    else:
        output = skill_root / "build" / "preview.png"
    output = output.resolve()
    if output.suffix.lower() != ".png":
        log("output must be a .png file: %s" % output)
        return 2
    if output.exists() and output.is_dir():
        log("output is a directory, not a .png file: %s" % output)
        return 2
    try:
        output.parent.mkdir(parents=True, exist_ok=True)
    except OSError as exc:
        log("cannot create output directory %s: %s" % (output.parent, exc))
        return 1

    # ---- VirtualTouchScreen checkout ------------------------------------
    vscreen_root, vscreen_script, error = find_vscreen(skill_root, args.vscreen)
    if error:
        log(error)
        return 2

    # ---- toolchain -------------------------------------------------------
    missing = missing_tools()
    if missing:
        log(
            "missing build tool(s) on PATH: %s. Install CMake >= 3.25, Ninja%s."
            % (
                ", ".join(missing),
                " and MinGW-w64 GCC (gcc/g++)" if os.name == "nt" else "",
            )
        )
        return 127
    cmake = shutil.which("cmake")

    # ---- CMake configure + build ----------------------------------------
    build_dir = build_directory(skill_root, runtime_dir, vscreen_root, ui_root, firmware_root)
    configure = [
        cmake,
        "-S", str(runtime_dir),
        "-B", str(build_dir),
        "-G", "Ninja",
        "-DVTS_PORTABLE=ON",
        "-DVSCREEN_ROOT=%s" % vscreen_root,
        "-DUI_ROOT=%s" % (ui_root if ui_root is not None else ""),
        "-DFIRMWARE_ROOT=%s" % (firmware_root if firmware_root is not None else ""),
        "-DCMAKE_BUILD_TYPE=Release",
    ]
    if os.name == "nt":
        configure.extend(["-DCMAKE_C_COMPILER=gcc", "-DCMAKE_CXX_COMPILER=g++"])

    log("virtual screen: %s" % vscreen_root)
    log("build directory: %s" % build_dir)
    log("output: %s" % output)

    code = run(configure, skill_root)
    if code != 0:
        log("CMake configure failed with exit code %d" % code)
        return code

    build = [
        cmake,
        "--build", str(build_dir),
        "--target", "ui_preview",
        "--parallel", str(BUILD_PARALLEL),
    ]
    code = run(build, skill_root)
    if code != 0:
        log("CMake build failed with exit code %d" % code)
        return code

    app = find_preview_binary(build_dir)
    if app is None:
        expected = "bin/ui_preview.exe" if os.name == "nt" else "bin/ui_preview"
        log("build succeeded but %s was not produced in %s" % (expected, build_dir))
        return 1

    # ---- hand the capture over to VirtualTouchScreen ---------------------
    command = [
        sys.executable,
        str(vscreen_script),
        "--app", str(app),
        "--width", str(args.width),
        "--height", str(args.height),
        "--output", str(output),
    ]
    for action in args.action or []:
        command.extend(["--action", action])
    command.extend(["--settle-ms", str(args.settle_ms)])
    if args.window:
        command.append("--window")

    code = run(command, vscreen_root)
    if code != 0:
        log("vscreen.py failed with exit code %d" % code)
    return code


if __name__ == "__main__":
    try:
        sys.exit(main())
    except KeyboardInterrupt:
        log("interrupted")
        sys.exit(130)
