#!/usr/bin/env python3
"""Install the same prebuilt HarmonyOS SDK as the UI registry release."""

import argparse
import subprocess
import sys
from pathlib import Path


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--work-dir", required=True, type=Path)
    # Old experiment launchers still supply build tools.
    for flag in ("sdk-root", "gn", "jobs"):
        parser.add_argument("--" + flag, help=argparse.SUPPRESS)
    args = parser.parse_args()
    script = Path(__file__).resolve().parents[3] / "scripts/build_skia.py"
    subprocess.run(
        [
            sys.executable,
            script,
            "--target",
            "aarch64-unknown-linux-ohos",
            "--build-dir",
            args.work_dir,
            "--prefix",
            args.work_dir,
        ],
        check=True,
    )


if __name__ == "__main__":
    main()
