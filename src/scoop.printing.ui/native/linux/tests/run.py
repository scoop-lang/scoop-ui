"""Run the GTK native panel against GTK's file backend, never a host printer.

Linux with GTK >= 4.18. Ubuntu packages: build-essential pkg-config libgtk-4-dev
xvfb xauth dbus-x11 poppler-utils python3. For the first six tests run
python3 src/scoop.printing.ui/native/linux/tests/run.py.

For the private D-Bus portal fixture also install python3-gi gir1.2-gtk-4.0
and run /usr/bin/python3 src/scoop.printing.ui/native/linux/tests/run.py --portal.
"""

import os
from pathlib import Path
import shlex
import subprocess
import sys
import tempfile


# No service directories. Even on a desktop with a portal installed, this bus
# cannot auto-start a real print portal or export this request to a user session.
BUS = """<busconfig>
  <type>session</type>
  <listen>unix:tmpdir=/tmp</listen>
  <policy context="default">
    <allow send_destination="*"/>
    <allow receive_sender="*"/>
    <allow own="*"/>
  </policy>
</busconfig>
"""


def verify_output(pdf):
    # Poppler rasterizes the actual print-to-file output. A red upper half and
    # blue lower half on both copies detects channel, placement and lifetime errors.
    subprocess.run(["pdftoppm", "-scale-to", "96", pdf, "page"], cwd=pdf.parent, check=True)
    pages = sorted(pdf.parent.glob("page-*.ppm"))
    assert len(pages) == 2, pages
    for page in pages:
        with page.open("rb") as image:
            assert image.readline().strip() == b"P6"
            width, height = map(int, image.readline().split())
            assert image.readline().strip() == b"255"
            pixels = image.read()
        for y, color in ((height // 4, b"\xff\0\0"), (3 * height // 4, b"\0\0\xff")):
            offset = (y * width + width // 2) * 3
            actual = pixels[offset:offset + 3]
            # Poppler may round 255 to 254 when downsampling the bands.
            assert len(actual) == 3 and max(abs(a - b) for a, b in zip(actual, color)) <= 2, page


def exercise(tool, scenario):
    with tempfile.TemporaryDirectory() as work:
        env = dict(PATH=os.environ["PATH"], HOME=work, TMPDIR=work, CUPS_SERVER="127.0.0.1:9",
                   CUPS_SERVERROOT=work, LC_ALL="C.UTF-8", GDK_BACKEND="x11",
                   GSK_RENDERER="cairo", GTK_A11Y="none", GSETTINGS_BACKEND="memory",
                   GDK_DEBUG="no-portals", GTK_USE_PORTAL="0")
        config = Path(work) / "bus.conf"
        config.write_text(BUS)
        command = [tool, scenario]
        if scenario.startswith("portal"):
            command = [sys.executable, Path(__file__).resolve().with_name("portal.py"), *command]
        if "portal" in scenario:
            env.update(GDK_DEBUG="portals", GTK_USE_PORTAL="1")
        subprocess.run(["xvfb-run", "-a", "dbus-run-session", f"--config-file={config}",
                        "--", *command],
                       cwd=work, env=env, timeout=30, check=True)
        outputs = list(Path(work).rglob("*.pdf"))
        if scenario in ("print", "portal"):
            assert len(outputs) == 1, outputs
            verify_output(outputs[0])
        else:
            assert not outputs, outputs
        if "portal" in scenario:
            assert not list(Path(work).rglob("gtkprint*")), "unretired private spool file"
        print(f"GTK {scenario} passed", flush=True)


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as build:
        tool = Path(build) / "gtk-test"
        source = Path(__file__).resolve().with_name("probe.c")
        flags = subprocess.check_output(
            ["pkg-config", "--cflags", "--libs", "gtk4-unix-print >= 4.18"], text=True
        )
        subprocess.run(["cc", "-std=c11", "-Wall", "-Wextra", "-Werror", source, "-o",
                        tool, *shlex.split(flags)], check=True)
        cases = ["print", "dismiss", "stop", "fail", "deny", "no-portal"]
        if "--portal" in sys.argv:
            cases.extend(["portal", "portal-cancel", "portal-fail", "portal-wait", "portal-late"])
        for scenario in cases:
            exercise(tool, scenario)
