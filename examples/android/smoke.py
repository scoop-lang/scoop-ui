"""Check the installed example on an emulator. Leave the system print dialog without submitting."""

import argparse
import re
import subprocess
import time
import xml.etree.ElementTree as ET

from package import ACTIVITY

APP = ACTIVITY.split("/")[0]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--serial", required=True)
    args = parser.parse_args()
    device = ["adb", "-s", args.serial]

    def shell(*command):
        subprocess.run([*device, "shell", *command], check=True, timeout=30)

    def observe():
        data = subprocess.check_output(
            [*device, "exec-out", "uiautomator", "dump", "/dev/tty"], timeout=20
        )
        xml, end, _ = data.partition(b"</hierarchy>")
        return list(ET.fromstring(xml + end).iter("node")) if end else []

    def find(name, matches, package=APP):
        deadline = time.monotonic() + 15
        while time.monotonic() < deadline:
            for node in observe():
                if node.get("package") == package and matches(node):
                    return node
        raise RuntimeError(f"{package} did not expose {name}")

    def button(label, enabled=True):
        return find(
            label,
            lambda node: (
                node.get("class") == "android.widget.Button"
                and label in (node.get("text"), node.get("content-desc"))
                and node.get("enabled") == str(enabled).lower()
            ),
        )

    def tap(node):
        left, top, right, bottom = map(int, re.findall(r"-?\d+", node.get("bounds")))
        shell("input", "tap", str((left + right) // 2), str((top + bottom) // 2))

    shell("am", "start", "-S", "-W", "-n", ACTIVITY)
    button("Print")
    tap(button("Restrict"))
    find("restriction notice", lambda node: node.get("text") == "Export disabled")
    button("Print", enabled=False)
    tap(button("Allow export"))
    tap(button("Print"))
    find(
        "print preview",
        lambda node: node.get("resource-id", "").endswith(":id/preview_page"),
        "com.android.printspooler",
    )
    shell("input", "keyevent", "KEYCODE_BACK")
    button("Print")
    tap(button("Terminal"))
    find("terminal", lambda node: node.get("content-desc") == "Terminal")
    shell("input", "text", "echo%sSCOOP_PTY_TEST")
    shell("input", "keyevent", "KEYCODE_ENTER")
    find(
        "shell output",
        lambda node: (
            node.get("content-desc") == "Terminal"
            and any(
                line.strip() == "SCOOP_PTY_TEST"
                for line in node.get("text", "").splitlines()
            )
        ),
    )
    tap(button("Preview"))
    button("Print")
    print("Print preview, export restrictions and PTY output passed", args.serial)


if __name__ == "__main__":
    main()
