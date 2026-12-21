#!/usr/bin/env python3
"""Exercise native Caldrex Forge entry points through the built engine."""

import argparse
import re
import subprocess
import tempfile
from pathlib import Path

REPOSITORY = Path(__file__).resolve().parents[1]


def invoke(
    engine, arguments, *, cwd=REPOSITORY, expected_status=0, expected_output=None, allow_x11_vsync_warning=False
):
    result = subprocess.run([str(engine), *arguments], cwd=cwd, capture_output=True, text=True, timeout=30)
    if result.returncode != expected_status or (expected_output is not None and result.stdout != expected_output):
        raise RuntimeError(f"{arguments}: exit {result.returncode}\n{result.stdout}\n{result.stderr}")
    stderr = result.stderr
    if allow_x11_vsync_warning:
        # Xvfb provides no GLX swap control extension. Other diagnostics still fail the smoke test.
        stderr = re.sub(
            r"^WARNING: Could not set V-Sync mode, as changing V-Sync mode is not supported by the graphics driver\.\n"
            r"[ \t]+at: set_use_vsync \(platform/linuxbsd/x11/gl_manager_x11\.cpp:\d+\)\n",
            "",
            stderr,
            flags=re.MULTILINE,
        )
    if expected_status == 0 and stderr:
        raise RuntimeError(f"{arguments}: {stderr}")
    return result


def check_cli(engine, *, native_only=False):
    invoke(engine, ["--forge-run", "word-count", "Caldrex Forge", "native CLI"], expected_output="4\n")
    invoke(engine, ["--forge-run", "word-count"], expected_output="0\n")
    invoke(engine, ["--forge-run", "word-count", "", "one\t two", "café 東京"], expected_output="4\n")
    invoke(engine, ["--forge-run", "word-count", "--test"], expected_output="1\n")
    for args in (["--forge-run"], ["--forge-run", "unknown"]):
        result = invoke(engine, args, expected_status=2, expected_output="")
        if "Usage:" not in result.stderr:
            raise RuntimeError(f"Missing usage diagnostic for {args}")
    invoke(engine, ["--version"])
    help_result = invoke(engine, ["--help"])
    if "Caldrex Forge" not in help_result.stdout or "--forge-run" not in help_result.stdout:
        raise RuntimeError("Native runtime is missing from engine help")

    if native_only:
        if "project.godot" in help_result.stdout or "--scene" in help_result.stdout:
            raise RuntimeError("Native runtime help exposes legacy scene startup")
        result = invoke(engine, ["--headless"], expected_status=1)
        if "Choose a native application" not in result.stderr:
            raise RuntimeError("Native runtime did not reject missing application")


def check_graphics(engine, windowed=False):
    scratch = REPOSITORY / ".ai" / "tmp"
    scratch.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="forge-native-", dir=scratch) as directory:
        project = Path(directory)
        for engine_dir in ("Caldrex Forge", "caldrex-forge"):
            (project / engine_dir / "app_userdata/Caldrex Forge Native Graphics").mkdir(parents=True)
        args = ["--forge-run", "graphics-demo", "--quit-after", "5"]
        if windowed:
            args.extend(["--display-driver", "x11", "--rendering-method", "gl_compatibility"])
        else:
            args.append("--headless")
        result = invoke(engine, args, cwd=project, allow_x11_vsync_warning=windowed)
        if "Caldrex Forge graphics: startup" not in result.stdout or "shutdown after 5 frames" not in result.stdout:
            raise RuntimeError(f"Unexpected lifecycle output:\n{result.stdout}")


def check_capability(engine, name, success_message, *, required=False):
    entry = f"{name.lower()}-demo"
    help_result = invoke(engine, ["--help"])
    if f"--forge-run {entry}" not in help_result.stdout:
        if required:
            raise RuntimeError(f"Native {name.lower()} example missing from a standalone build")
        print(f"Native {name.lower()} example unavailable in this build.")
        return
    scratch = REPOSITORY / ".ai" / "tmp"
    scratch.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix=f"forge-{name.lower()}-", dir=scratch) as directory:
        project = Path(directory)
        for engine_dir in ("Caldrex Forge", "caldrex-forge"):
            (project / engine_dir / f"app_userdata/Caldrex Forge Native {name}").mkdir(parents=True)
        result = invoke(
            engine, ["--forge-run", entry, "--headless", "--fixed-fps", "60", "--quit-after", "8"], cwd=project
        )
        if success_message not in result.stdout:
            raise RuntimeError(f"{name} lifecycle failed:\n{result.stdout}")
    print(f"Native {name.lower()} checks passed.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("executable", type=Path)
    parser.add_argument("--windowed", action="store_true")
    parser.add_argument("--native-only", action="store_true")
    args = parser.parse_args()
    executable = args.executable.resolve()
    check_cli(executable, native_only=args.native_only)
    check_graphics(executable, windowed=args.windowed)
    check_capability(
        executable, "Physics", "Caldrex Forge physics: 2D and 3D bodies advanced", required=args.native_only
    )
    check_capability(
        executable, "Navigation", "Caldrex Forge navigation: 2D and 3D paths found", required=args.native_only
    )
    check_capability(
        executable, "Audio", "Caldrex Forge audio: waveform synthesized and mixed", required=args.native_only
    )
    check_capability(
        executable,
        "Resources",
        "Caldrex Forge resources: image, binary resource and text verified",
        required=args.native_only,
    )
    print("Native CLI and five-frame graphical lifecycle checks passed.")
