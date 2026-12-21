#!/usr/bin/env python3
"""Exercise native Caldrex Forge entry points through the built engine."""

import re
import subprocess
import sys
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


def check_cli(engine):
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


if __name__ == "__main__":
    if len(sys.argv) not in (2, 3) or (len(sys.argv) == 3 and sys.argv[2] != "--windowed"):
        raise SystemExit("Usage: python tests/forge_native_runtime.py <engine executable> [--windowed]")
    executable = Path(sys.argv[1]).resolve()
    check_cli(executable)
    check_graphics(executable, windowed="--windowed" in sys.argv[2:])
    print("Native CLI and five-frame graphical lifecycle checks passed.")
