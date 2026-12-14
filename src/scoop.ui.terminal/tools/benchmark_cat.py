#!/usr/bin/env python3
"""在待测终端前台运行，分别测量 cat 退出和其后光标位置查询完成的时间。"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import select
import statistics
import termios
import time


def query_cursor():
    os.write(1, b"\x1b[6n")
    deadline = time.monotonic() + 8
    reply = b""
    while len(reply) < 64:
        left = deadline - time.monotonic()
        if left <= 0 or not select.select([0], [], [], left)[0]:
            raise TimeoutError("8 秒内未收到光标位置回复，请直接在待测终端前台运行")
        chunk = os.read(0, 64)
        if not chunk:
            break
        reply += chunk
        match = re.fullmatch(rb"\x1b\[(\d+);(\d+)R", reply)
        if match:
            return list(map(int, match.groups()))
    raise RuntimeError("光标位置回复不完整或夹杂键盘输入")


def measure(source, sync):
    if sync:
        os.write(1, b"\x1b[?2026h")
    try:
        start = time.monotonic_ns()
        pid = os.posix_spawn("/bin/cat", ["/bin/cat", str(source)], os.environ)
        _, status, usage = os.wait4(pid, 0)
        exited = time.monotonic_ns()
    finally:
        if sync:
            os.write(1, b"\x1b[?2026l")
    if status != 0:
        raise RuntimeError(f"cat 执行失败，wait 状态为 {status}")
    cursor = query_cursor()
    replied = time.monotonic_ns()
    return {
        "cat_ms": (exited - start) / 1e6,
        "cpu_ms": (usage.ru_utime + usage.ru_stime) * 1000,
        "reply_ms": (replied - start) / 1e6,
        "cursor": cursor,
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("file", type=Path, help="可信的本地文本文件，内容会在终端显示")
    parser.add_argument("-n", type=int, default=5, help="重复次数，默认 5")
    parser.add_argument("--sync", action="store_true", help="每次输出用 DEC 2026 包围")
    parser.add_argument("--json", type=Path, help="另存结果到新文件")
    args = parser.parse_args()
    if not os.isatty(0) or not os.isatty(1) or os.ttyname(0) != os.ttyname(1):
        parser.error("标准输入、输出必须连接同一终端")
    if args.n < 1 or not args.file.is_file():
        parser.error("请提供已有文件，重复次数应大于 0")
    source = args.file.resolve()
    samples = []
    time.sleep(0.5)
    size = os.get_terminal_size()
    saved = termios.tcgetattr(0)
    mode = termios.tcgetattr(0)
    mode[3] &= ~(termios.ICANON | termios.ECHO)
    mode[6][termios.VMIN] = 1
    mode[6][termios.VTIME] = 0
    try:
        termios.tcsetattr(0, termios.TCSANOW, mode)
        query_cursor()
        for _ in range(args.n):
            time.sleep(0.22)
            samples.append(measure(source, args.sync))
    finally:
        termios.tcsetattr(0, termios.TCSANOW, saved)
    medians = {
        k: statistics.median(row[k] for row in samples)
        for k in ("cat_ms", "cpu_ms", "reply_ms")
    }
    print(f"\n{size.columns}×{size.lines}，{source.stat().st_size} 字节，"
          f"{args.n} 次，DEC 2026 {'开' if args.sync else '关'}。下列时间为毫秒。")
    print("轮次       cat 退出    cat CPU     收到光标回复")
    for i, row in [*enumerate(samples, 1), ("中位", medians)]:
        print(f"{i!s:>4}    {row['cat_ms']:10.3f}  {row['cpu_ms']:9.3f}    {row['reply_ms']:12.3f}")
    if args.json:
        with source.open("rb") as data:
            digest = hashlib.file_digest(data, "sha256").hexdigest()
        result = {"columns": size.columns, "rows": size.lines, "sync": args.sync,
                  "file_bytes": source.stat().st_size, "sha256": digest,
                  "samples": samples, "medians": medians}
        with args.json.open("x", encoding="utf-8") as out:
            json.dump(result, out, indent=2)


if __name__ == "__main__":
    main()
