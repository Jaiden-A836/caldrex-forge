#!/usr/bin/env python3
"""Exercise native Caldrex Forge entry points through the built engine."""

import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

REPOSITORY = Path(__file__).resolve().parents[1]


def invoke(engine, arguments, *, cwd=REPOSITORY, expected_status=0, expected_output=None):
    result = subprocess.run([str(engine), *arguments], cwd=cwd, capture_output=True, text=True, timeout=30)
    if result.returncode != expected_status or (expected_output is not None and result.stdout != expected_output):
        raise RuntimeError(f"{arguments}: exit {result.returncode}\n{result.stdout}\n{result.stderr}")
    if expected_status == 0 and result.stderr:
        raise RuntimeError(f"{arguments}: {result.stderr}")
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
    if "--forge-run" not in help_result.stdout:
        raise RuntimeError("Native runtime is missing from engine help")
    return "--path <directory>" in help_result.stdout


def check_graphics(engine, supports_path):
    scratch = REPOSITORY / ".ai" / "tmp"
    scratch.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="forge-native-", dir=scratch) as directory:
        project = Path(directory)
        shutil.copyfile(REPOSITORY / "examples/native-graphics/project.godot", project / "project.godot")
        (project / ".godot").mkdir()
        (project / ".godot/global_script_class_cache.cfg").write_text("list=[]\n", encoding="utf-8")
        (project / "Godot/app_userdata/Caldrex Forge Native Graphics").mkdir(parents=True)
        args = ["--forge-run", "graphics-demo", "--headless", "--quit-after", "5"]
        if supports_path:
            args.extend(["--path", str(project)])
        else:
            # Export templates without path overrides look next to the executable.
            shutil.copy2(engine, project / engine.name)
            if engine.name.endswith(".console.exe"):
                sibling = engine.with_name(engine.name.replace(".console.exe", ".exe"))
                shutil.copy2(sibling, project / sibling.name)
            engine = project / engine.name
        result = invoke(engine, args, cwd=project)
        if "Caldrex Forge graphics: startup" not in result.stdout or "shutdown after 5 frames" not in result.stdout:
            raise RuntimeError(f"Unexpected lifecycle output:\n{result.stdout}")


if __name__ == "__main__":
    if len(sys.argv) != 2:
        raise SystemExit("Usage: python tests/forge_native_runtime.py <engine executable>")
    executable = Path(sys.argv[1]).resolve()
    path_override = check_cli(executable)
    check_graphics(executable, path_override)
    print("Native CLI and five-frame graphical lifecycle checks passed.")
