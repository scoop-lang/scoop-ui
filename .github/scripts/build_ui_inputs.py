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


def skia_options(target):
    sys.path.insert(0, "tools/scripts/registry")
    from build_native import fetch_gn

    options = ["--gn", fetch_gn(WORK), "--jobs", str(os.cpu_count() or 2)]
    if target == "wasm32-unknown-wasmgc":
        return [*options, "--webgpu"]
    if "llvm-mingw" in target:
        # Use the same CRT and LLVM-MinGW distribution as the release toolchain.
        sys.path.insert(0, str(COMPILER_SCRIPTS))
        from package_inputs import prepare_mingw

        prefix = prepare_mingw(WORK / "downloads", WORK / "mingw", target.rsplit("-", 1)[-1])
        return [*options, "--cc", prefix / "bin/clang.exe"]
    if target.endswith(("-gnu", "-ohos", "-msvc-ucrt")):
        show = subprocess.check_output(["scoopup", "show"], text=True)
        sdk = Path(
            next(
                line.removeprefix("Root: ")
                for line in show.splitlines()
                if line.startswith("Root: ")
            )
        )
        clang = "clang-cl.exe" if target.endswith("-msvc-ucrt") else "clang"
        options += ["--cc", sdk / "libexec/llvm/bin" / clang]
        if target.endswith("-ohos"):
            options += ["--native-sysroot", sdk / "lib" / target / "native/sysroot"]
    return options


def build(target, recipes):
    output = WORK / "inputs"
    output.mkdir(parents=True, exist_ok=True)
    for recipe in recipes:
        options = ["--target", target, "--build-dir", WORK / recipe, "--prefix", output]
        if recipe == "skia":
            script = PROJECT / "scripts/build_skia.py"
            options += skia_options(target)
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
