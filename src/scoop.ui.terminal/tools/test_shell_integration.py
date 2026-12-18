"""Exercise the opt-in startup scripts in real interactive Unix shells on a PTY."""

import os
import pty
import select
import shutil
import signal
import tempfile
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1] / "shell-integration"
START = b"\x1b]133;A\x07"
PROMPT = b"\x1b]133;B\x07"
EXECUTE = b"\x1b]133;C\x07"


def read_prompt(fd):
    deadline = time.monotonic() + 5
    data = bytearray()
    while PROMPT not in data:
        if time.monotonic() >= deadline:
            raise TimeoutError(f"waiting for prompt: {bytes(data[-400:])!r}")
        if select.select([fd], [], [], 0.2)[0]:
            data.extend(os.read(fd, 65536))
    return bytes(data)


def check(shell, folder):
    bash = shell.name == "bash"
    rc = folder / (".bashrc" if bash else ".zshrc")
    script = ROOT / ("scoop-terminal.bash" if bash else "scoop-terminal.zsh")
    # Existing prompt hooks must see the command's status, and sourcing twice is idempotent.
    hook = (
        'PROMPT_COMMAND=\'printf "prior-hook=%s\\n" "$?"\''
        if bash
        else "function prior_hook { printf 'prior-hook=%s\\n' \"$?\"; }; precmd_functions=(prior_hook)"
    )
    rc.write_text(f'PS1=\'probe$ \'\n{hook}\nsource "$SCOOP_HOOK"\nsource "$SCOOP_HOOK"\n')
    pid, fd = pty.fork()
    if pid == 0:
        os.chdir(folder)
        os.environ.update(
            TERM="xterm-256color",
            TERM_PROGRAM="scoop-terminal",
            ZDOTDIR=str(folder),
            HISTFILE="/dev/null",
            SCOOP_HOOK=str(script),
            BASH_SILENCE_DEPRECATION_WARNING="1",
        )
        arguments = ["--noprofile", "--rcfile", str(rc), "-i"] if bash else ["-d", "-i"]
        os.execv(shell, [str(shell), *arguments])
    try:
        first = read_prompt(fd)
        assert first.count(START) == 1 and b"%E4%B8%AD" in first and b"%25" in first, first
        for command, status in [(b"false", b"1"), (b"echo scooptail", b"0")]:
            os.write(fd, command + b"\r")
            data = read_prompt(fd)
            end = b"\x1b]133;D;" + status + b"\x07"
            assert data.count(EXECUTE) == 1 and data.count(START) == 1, data
            assert data.index(EXECUTE) < data.index(end) < data.index(START), data
            assert b"prior-hook=" + status in data, data
    finally:
        os.kill(pid, signal.SIGHUP)
        os.close(fd)
        os.waitpid(pid, 0)


if __name__ == "__main__":
    candidates = [shutil.which("bash"), "/bin/bash", shutil.which("zsh")]
    paths = {Path(s).resolve() for s in candidates if s and Path(s).exists()}
    if not paths:
        raise SystemExit("No interactive Bash or Zsh found")
    for shell in sorted(paths):
        with tempfile.TemporaryDirectory(prefix="scoop shell 中 % ") as folder:
            check(shell, Path(folder))
        print(f"{shell}: passed")
