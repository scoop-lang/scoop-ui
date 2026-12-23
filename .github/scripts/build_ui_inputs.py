"""Stage the native inputs selected by the registry plan for one UI release target."""

import json
import os
import subprocess
import sys
import tarfile
from pathlib import Path

PROJECT = Path(__file__).resolve().parents[2]
COMPILER_SCRIPTS = Path("compiler/scripts")
WORK = Path("native-work").resolve()


def build(target, recipes):
    output = WORK / "inputs"
    output.mkdir(parents=True, exist_ok=True)
    for recipe in recipes:
        options = ["--target", target, "--build-dir", WORK / recipe, "--prefix", output]
        if recipe == "skia":
            script = PROJECT / "scripts/build_skia.py"
            if target == "wasm32-unknown-wasmgc":
                options.append("--webgpu")
        elif recipe in ("gtk", "tray"):
            script = COMPILER_SCRIPTS / f"prepare_{recipe}.py"
        else:
            raise ValueError(f"Unknown UI native recipe: {recipe}")
        subprocess.run([sys.executable, script, *options], check=True)

    with tarfile.open(WORK / f"{target}.tar", "w", dereference=True) as archive:
        for item in sorted(output.iterdir()):
            if item.is_dir() or item.suffix == ".a":
                archive.add(item, arcname=item.name)


if __name__ == "__main__":
    build(os.environ["TARGET"], json.loads(os.environ["CONE_RECIPES"]))
