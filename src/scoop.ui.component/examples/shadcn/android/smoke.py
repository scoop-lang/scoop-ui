"""Restart the installed Gallery and exercise its Android text, touch and accessibility paths."""

import argparse
import re
import subprocess
import time
import xml.etree.ElementTree as ET

from build import ACTIVITY


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--serial", required=True, help="adb device serial")
    args = parser.parse_args()
    device = ["adb", "-s", args.serial]

    def shell(*command):
        subprocess.run([*device, "shell", *command], check=True, timeout=45)

    def observe():
        raw = subprocess.check_output(
            [*device, "exec-out", "uiautomator", "dump", "/dev/tty"], timeout=25
        )
        xml, end, _ = raw.partition(b"</hierarchy>")
        if not end:
            raise RuntimeError("Unable to read Android accessibility tree")
        return [
            node
            for node in ET.fromstring(xml + end).iter("node")
            if node.get("package") == ACTIVITY.split("/")[0]
        ]

    def find(nodes, role, label):
        for node in nodes:
            if (
                node.get("class") == "android.widget." + role
                and label in (node.get("content-desc"), node.get("text"))
                and node.get("enabled") == "true"
            ):
                return node
        raise RuntimeError(f"Gallery did not expose {role} {label!r}")

    def tap(node):
        left, top, right, bottom = map(int, re.findall(r"-?\d+", node.get("bounds")))
        shell("input", "tap", str((left + right) // 2), str((top + bottom) // 2))

    shell("am", "start", "-S", "-W", "-n", ACTIVITY)
    time.sleep(2)
    tap(find(observe(), "EditText", "Search examples"))
    time.sleep(2)
    # API 30 Gboard annotates a word between key events. The next key must
    # append to the selection without overwriting the composing region.
    shell("input", "text", "Button")
    shell("input", "keyevent", "KEYCODE_TAB")
    filtered = observe()
    find(filtered, "EditText", "Button")
    tap(find(filtered, "Button", "Button"))
    detail = observe()
    find(detail, "TextView", "Action count: 0")
    tap(find(detail, "Button", "Continue"))
    find(observe(), "TextView", "Action count: 1")
    print("Gallery search and button activation passed on", args.serial)


if __name__ == "__main__":
    main()
