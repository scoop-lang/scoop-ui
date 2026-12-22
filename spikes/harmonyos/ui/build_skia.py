#!/usr/bin/env python3
"""Build the repository's pinned Skia for the HarmonyOS UI experiment."""

import argparse
import json
import subprocess
import sys
import tarfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT / "scripts"))
from build_skia import FREETYPE_PACKAGE, OPTIONS, PACKAGES  # noqa: E402
from skia_support import patch_environment  # noqa: E402

LIBRARIES = (
    "skia",
    "skparagraph",
    "skshaper",
    "skunicode_core",
    "skunicode_icu",
    "svg",
    "skresources",
    "harfbuzz",
    "icu",
    "expat",
    "png",
    "jpeg",
    "jpeg12",
    "jpeg16",
    "skcms",
    "freetype2",
)


def run(command, cwd=None, env=None):
    print(" ".join(map(str, command)), flush=True)
    subprocess.run(list(map(str, command)), cwd=cwd, env=env, check=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--sdk-root", required=True, type=Path)
    parser.add_argument("--gn", required=True, type=Path)
    parser.add_argument("--work-dir", required=True, type=Path)
    parser.add_argument("--jobs", type=int, default=8)
    args = parser.parse_args()
    work = args.work_dir.resolve()
    source = work / "source"
    work.mkdir(parents=True, exist_ok=True)
    vendor = ROOT / "vendor/skia"
    if not source.exists():
        for name, archive_root, destination in (*PACKAGES, FREETYPE_PACKAGE):
            output = source / destination
            with tarfile.open(vendor / (name + ".tar.xz")) as archive:
                if archive_root:
                    archive.extractall(work, filter="data")
                    output.parent.mkdir(parents=True, exist_ok=True)
                    (work / archive_root).rename(output)
                else:
                    output.mkdir(parents=True, exist_ok=True)
                    archive.extractall(output, filter="data")
        run(
            [
                "git",
                "apply",
                *(
                    vendor / "patches" / name
                    for name in (
                        "python-command.patch",
                        "text-baselines.patch",
                        "graphics-pathops.patch",
                    )
                ),
            ],
            cwd=source,
            env=patch_environment(source),
        )
    ndk = args.sdk_root.resolve() / "native"
    flags = [
        "--target=aarch64-linux-ohos",
        "--sysroot=" + str(ndk / "sysroot"),
        "-fno-emulated-tls",
        "-fPIC",
        "-D_LIBCPP_ENABLE_EXPERIMENTAL",
    ]
    options = dict(
        OPTIONS,
        **{
            "target_os": "linux",
            "target_cpu": "arm64",
            "cc": str(ndk / "llvm/bin/clang"),
            "cxx": str(ndk / "llvm/bin/clang++"),
            "ar": str(ndk / "llvm/bin/llvm-ar"),
            "skia_use_metal": False,
            "skia_use_gl": True,
            "skia_use_egl": True,
            "skia_gl_standard": "gles",
            "skia_use_fontconfig": False,
            "skia_use_freetype": True,
            "skia_use_system_freetype2": False,
            "extra_cflags": flags,
            "extra_asmflags": flags,
            "extra_ldflags": flags,
            "python_executable": sys.executable,
        },
    )
    objects = work / "objects"
    objects.mkdir(exist_ok=True)
    (objects / "args.gn").write_text(
        "".join(f"{key} = {json.dumps(value)}\n" for key, value in options.items())
    )
    run([args.gn, "gen", objects, "--script-executable=" + sys.executable], cwd=source)
    run(["ninja", "-C", objects, "-j", args.jobs, *LIBRARIES[:7]])
    combined = work / "libscoop_skia.a"
    combined.unlink(missing_ok=True)
    run(
        [
            ndk / "llvm/bin/llvm-ar",
            "qcL",
            combined,
            *(objects / ("lib" + name + ".a") for name in LIBRARIES),
        ]
    )
    run([ndk / "llvm/bin/llvm-ar", "s", combined])


if __name__ == "__main__":
    main()
