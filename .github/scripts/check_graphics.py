"""Exercise the checkout against its own Skia, even before its Cones are published."""

import os
import shlex
import shutil
import subprocess
import sys
import tomllib
from pathlib import Path

from build_ui_inputs import WORK


def main():
    driver = os.environ["DRIVER"]
    target = os.environ["TARGET"]
    temp = Path(os.environ["RUNNER_TEMP"])
    show = subprocess.check_output(["scoopup", "show"], text=True)
    root = next(line[6:] for line in show.splitlines() if line.startswith("Root: "))
    sdk = temp / "drawing-sdk"
    shutil.copytree(root, sdk, dirs_exist_ok=True)
    native = sdk / "lib" / target
    # Copy the same GTK include layout that the release recipe stages on Linux.
    if target.endswith("-linux-gnu"):
        flags = subprocess.check_output(
            ["pkg-config", "--cflags-only-I", "gtk4", "libadwaita-1"], text=True
        )
        for flag in shlex.split(flags):
            if flag.startswith("-I"):
                shutil.copytree(flag[2:], native / "include/gtk", dirs_exist_ok=True)

    subprocess.run(
        [
            sys.executable,
            "scripts/build_skia.py",
            "--target",
            target,
            "--build-dir",
            WORK / "skia",
            "--prefix",
            native,
        ],
        check=True,
    )
    manifest = Path("Cone.toml")
    original = manifest.read_bytes()

    def run(*args):
        subprocess.run([driver, *args, "--release", "--sysroot", sdk], check=True)

    android = target == "aarch64-linux-android"
    names = ("graphics", "graphics.text", "window", "surface", "ui")
    root_manifest = tomllib.loads(original.decode())
    if android:
        members = root_manifest["workspace"]["members"]
        names = tuple(Path(member).name.removeprefix("scoop.") for member in members)

    # Test the checked-out bindings against their pinned native SDK.
    try:
        existing = root_manifest.get("overrides", {})
        additions = "".join(
            f'"scoop:scoop.{name}" = {{ path = "src/scoop.{name}" }}\n'
            for name in names
            if f"scoop:scoop.{name}" not in existing
        )
        source = original.decode().replace("\r\n", "\n")
        if "overrides" not in root_manifest:
            source += "\n[overrides]\n"
        header = "[overrides]\n"
        manifest.write_bytes(source.replace(header, header + additions, 1).encode())
        if android:
            run("check", "src/scoop.ui.markdown", "--target", target)
            for package in ("graphics", "window", "printing.ui", "ui.terminal"):
                run("test", f"src/scoop.{package}", "--target", target, "--no-run")
            for script in (
                "src/scoop.ui.component/examples/shadcn/android/build.py",
                "examples/android/package.py",
            ):
                subprocess.run(
                    [sys.executable, script],
                    env=dict(os.environ, SCOOP_SYSROOT=str(sdk)),
                    check=True,
                )
            return
        run("check", "--workspace")
        run("test", "src/scoop.graphics", "--filter", "PortableDrawingTest")
        run("test", "src/scoop.graphics", "--filter", "ImageDecodingTest")
        run("test", "src/scoop.graphics.text", "--filter", "LineOutputTest")
        output = temp / "text-output.pdf"
        output.unlink(missing_ok=True)
        os.environ["SCOOP_TEST_PDF"] = str(output)
        run("test", "src/scoop.graphics.text", "--test-cone", "output")
        if target.endswith("-linux-gnu"):
            subprocess.run(
                [
                    sys.executable,
                    ".github/scripts/check_text_output.py",
                    output,
                ],
                check=True,
            )
        elif target.endswith("-darwin"):
            subprocess.run(
                ["swift", ".github/scripts/check_text_output.swift", output],
                check=True,
            )
        run("test", "src/scoop.ui", "--filter", "SelectionLifetimeTest")
        run("test", "src/scoop.ui", "--filter", "ReadOnlyGeometryTest")
        run("test", "src/scoop.printing.ui")
        run("check", "src/scoop.printing.ui", "--example", "preview")
        if target.endswith("-linux-gnu"):
            # Run the actual two-page preview under Xvfb without exposing a host printer.
            subprocess.run(
                [
                    "dbus-run-session",
                    "--",
                    "xvfb-run",
                    "-a",
                    driver,
                    "test",
                    "src/scoop.printing.ui",
                    "--test-cone",
                    "preview",
                    "--release",
                    "--sysroot",
                    sdk,
                ],
                env=dict(
                    os.environ,
                    GDK_BACKEND="x11",
                    LIBGL_ALWAYS_SOFTWARE="1",
                    SCOOP_RENDERER="gles",
                    SCOOP_PRINT_PREVIEW_WINDOW="1",
                    CUPS_SERVER="127.0.0.1:9",
                ),
                check=True,
                timeout=600,
            )
            subprocess.run(
                [
                    "dbus-run-session",
                    "--",
                    "xvfb-run",
                    "-a",
                    driver,
                    "test",
                    "src/scoop.ui",
                    "--release",
                    "--sysroot",
                    sdk,
                    "--test-cone",
                    "layout-results",
                    "--filter",
                    "UnfocusedEditorLayoutTest",
                ],
                env=dict(
                    os.environ,
                    GDK_BACKEND="x11",
                    LIBGL_ALWAYS_SOFTWARE="1",
                    SCOOP_RENDERER="gles",
                ),
                check=True,
                timeout=300,
            )
        else:
            run("test", "src/scoop.printing.ui", "--test-cone", "preview")
    finally:
        manifest.write_bytes(original)


if __name__ == "__main__":
    main()
