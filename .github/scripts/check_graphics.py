"""Exercise the checkout against its own Skia, even before its Cones are published."""

import json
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
    # Match the GTK and tray include directories used by the release recipes.
    if target.endswith("-linux-gnu"):
        flags = subprocess.check_output(
            ["pkg-config", "--cflags-only-I", "gtk4", "libadwaita-1", "dbusmenu-glib-0.4"],
            text=True,
        )
        for flag in shlex.split(flags):
            if flag.startswith("-I"):
                headers = Path(flag[2:])
                tray = (headers / "libdbusmenu-glib/menuitem.h").is_file()
                destination = native / "include" / ("tray" if tray else "gtk")
                shutil.copytree(headers, destination, dirs_exist_ok=True)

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

    def run(*args):
        subprocess.run([driver, *args, "--release", "--sysroot", sdk], check=True)

    android = target == "aarch64-linux-android"
    members = tomllib.loads(manifest.read_text("utf-8"))["workspace"]["members"]
    paths = [Path(member) for member in members]
    sys.path.insert(0, str(Path(".base/scripts/registry").resolve()))
    from prepare_ci import stage_printing

    staging = temp / "printing"
    stage_printing(target, staging, Path.cwd())
    # A sparse checkout has a workspace manifest but only a subset of its members.
    for source in (
        Path(".base/src/scoop.printing"),
        Path(".pdf/src/scoop.pdf.ui"),
        Path(".pdf/src/scoop.pdf.writer"),
    ):
        shutil.copytree(source, staging / source.name)
    paths.extend(staging.iterdir())
    # Standalone projects resolve dependencies from their own manifests.
    manifests = [manifest]
    if android:
        manifests.extend(
            [
                Path("examples/android/Cone.toml"),
                Path("src/scoop.ui.component/examples/shadcn/android/Cone.toml"),
            ]
        )
    elif target.endswith("-linux-gnu"):
        manifests.append(Path("src/scoop.window/examples/chrome/Cone.toml"))
    originals = {path: path.read_bytes() for path in manifests}
    try:
        for path in manifests:
            with path.open("a", encoding="utf-8") as workspace:
                workspace.write("\n[overrides]\n")
                for folder in paths:
                    location = json.dumps(folder.resolve().as_posix())
                    workspace.write(f'"scoop:{folder.name}" = {{ path = {location} }}\n')
        if android:
            run("check", "src/scoop.ui.markdown", "--target", target)
            for package in ("graphics", "input", "window", "printing.ui", "ui.terminal"):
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
        run("test", "src/scoop.icons.lucide")
        run("test", "src/scoop.ui.terminal")
        run("test", "src/scoop.input")
        run("test", "src/scoop.window", "--test-cone", "clicks")
        if target.endswith("-linux-gnu"):
            run("test", "src/scoop.window/examples/chrome")
            subprocess.run(
                [
                    "dbus-run-session",
                    "--",
                    "xvfb-run",
                    "-a",
                    driver,
                    "test",
                    "src/scoop.window",
                    "--filter",
                    "LinuxInputSessionTest",
                    "--release",
                    "--sysroot",
                    sdk,
                ],
                env=dict(os.environ, GDK_BACKEND="x11", SCOOP_WINDOW_BACKEND="x11"),
                check=True,
                timeout=600,
            )
        run("test", "src/scoop.graphics", "--filter", "PortableDrawingTest")
        run("test", "src/scoop.graphics", "--filter", "ImageDecodingTest")
        run("test", "src/scoop.graphics.emf")
        run("test", "src/scoop.graphics.tiff")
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
        for path, original in originals.items():
            path.write_bytes(original)


if __name__ == "__main__":
    main()
