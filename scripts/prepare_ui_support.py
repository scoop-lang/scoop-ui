"""Fetch a pinned scoop-ui-support SDK and stage its owned files into a target prefix."""

import errno
import hashlib
import json
import os
import subprocess
import tarfile
import tempfile
from contextlib import contextmanager
from pathlib import Path

import tomllib

LOCK = Path(__file__).with_name("ui-support.toml")
RELEASES = "https://github.com/scoop-lang/scoop-ui-support/releases/download"


def digest(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def verify(path, expected):
    if digest(path) != expected:
        raise ValueError(f"SHA-256 mismatch for {path}")


def obtain(name, cache, local, offline):
    if local is not None:
        # A local maintainer can test an unpublished SDK without changing the release pin.
        path = local / name
        checksums = local / "SHA256SUMS"
        if checksums.is_file():
            entries = (line.split() for line in checksums.read_text(encoding="ascii").splitlines())
            verify(path, {filename: value for value, filename in entries}[name])
        return path
    with LOCK.open("rb") as stream:
        lock = tomllib.load(stream)
    tag = lock["tag"]
    expected = lock["sha256"][name]
    path = cache / "scoop-ui-support" / tag / name
    if path.exists():
        verify(path, expected)
        return path
    if offline:
        raise FileNotFoundError(f"Missing cached UI SDK in offline mode: {path}")
    path.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=path.parent) as temp:
        staged = Path(temp) / name
        subprocess.run(
            ["curl", "-fsSL", "--retry", "4", "-o", staged, f"{RELEASES}/{tag}/{name}"],
            check=True,
        )
        verify(staged, expected)
        os.replace(staged, path)
    return path


def install(archive, component, target, prefix, library, headers, required):
    """Validate the entire payload before replacing anything in the shared sysroot."""
    prefix.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=prefix) as temp:
        stage = Path(temp)
        with tarfile.open(archive, "r:xz") as sdk:
            for item in sdk:
                if not (item.isfile() or item.isdir()):
                    raise ValueError(f"Unexpected SDK member: {item.name}")
                sdk.extract(item, stage, filter="data")
        info = json.loads((stage / "support.json").read_text(encoding="utf-8"))
        if (info.get("schema"), info.get("component"), info.get("target")) != (
            1,
            component,
            target,
        ):
            raise ValueError(f"SDK identity mismatch for {archive}")
        for name in required:
            path = stage / headers / name
            if not path.is_file() or not path.stat().st_size:
                raise ValueError(f"Missing SDK header: {name}")
        with (stage / library).open("rb") as stream:
            if stream.read(8) != b"!<arch>\n" or not stream.read(1):
                raise ValueError(f"Invalid static library: {library}")

        destination = prefix / headers
        destination.parent.mkdir(parents=True, exist_ok=True)
        previous = stage / "previous"
        if destination.exists():
            destination.rename(previous)
        try:
            (stage / headers).rename(destination)
            (stage / library).replace(prefix / library)
        except OSError:
            if destination.exists():
                destination.rename(stage / headers)
            if previous.exists():
                previous.rename(destination)
            raise


def prepare(component, args, library, headers, required):
    name = f"{component}-{args.target}.tar.xz"
    directory = args.download_dir or args.build_dir / "downloads"
    prefix = args.prefix or args.build_dir / "prefix"
    args.build_dir.mkdir(parents=True, exist_ok=True)
    with build_lock(args.build_dir / "build.lock"):
        archive = obtain(name, directory, args.support_dir, args.offline)
        install(archive, component, args.target, prefix, library, headers, required)
    print(f"Prepared {component} for {args.target}: {prefix}")


@contextmanager
def build_lock(path):
    with path.open("a+b") as lock:
        if os.name == "nt":
            import msvcrt

            lock.seek(0)
            while True:
                try:
                    msvcrt.locking(lock.fileno(), msvcrt.LK_LOCK, 1)
                    break
                except OSError as error:
                    # LK_LOCK retries for ten seconds; installing headers can take longer.
                    if error.errno not in (errno.EACCES, errno.EDEADLK):
                        raise
            try:
                yield
            finally:
                lock.seek(0)
                msvcrt.locking(lock.fileno(), msvcrt.LK_UNLCK, 1)
        else:
            import fcntl

            fcntl.flock(lock, fcntl.LOCK_EX)
            yield
