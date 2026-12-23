#!/usr/bin/env python3
"""Install the precompiled Skia and HarfBuzz SDK for the requested Scoop target."""

import argparse
import os
import re
import subprocess
import tarfile
from pathlib import Path

from prepare_ui_support import prepare

WASM = "wasm32-unknown-wasmgc"
HEADERS = (
    "include/core/SkCanvas.h",
    "include/docs/SkPDFDocument.h",
    "modules/skparagraph/include/Paragraph.h",
    "third_party/externals/harfbuzz/src/hb.h",
    "include/codec/SkWebpDecoder.h",
    "include/encode/SkWebpEncoder.h",
)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--target", required=True)
    parser.add_argument("--build-dir", type=Path, required=True)
    parser.add_argument("--prefix", type=Path, help="install directory (default: BUILD_DIR/prefix)")
    parser.add_argument("--support-dir", type=Path, default=os.environ.get("SCOOP_UI_SUPPORT_DIR"))
    parser.add_argument("--download-dir", type=Path, default=os.environ.get("SCOOP_DOWNLOAD_DIR"))
    parser.add_argument("--offline", action="store_true", help="use local or cached archives only")
    parser.add_argument("--webgpu", action="store_true", help="select the WebGL + WebGPU Wasm SDK")
    # Released Scoop vendor-gui recipes pass these even when no compiler is needed.
    for flag in ("gn", "cc", "cxx", "sdk", "native-sysroot", "jobs"):
        parser.add_argument("--" + flag, help=argparse.SUPPRESS)
    args = parser.parse_args()
    if not re.fullmatch("[a-z0-9_]+(-[a-z0-9_]+)+", args.target):
        parser.error("invalid target triple")
    if args.webgpu and args.target != WASM:
        parser.error("--webgpu requires the Wasm GC target")
    component = "skia-webgpu" if args.webgpu else "skia"
    try:
        prepare(component, args, "libscoop_skia.a", "include/skia", HEADERS)
    except (KeyError, ValueError, OSError, tarfile.TarError, subprocess.CalledProcessError) as error:
        parser.error(str(error))


if __name__ == "__main__":
    main()
