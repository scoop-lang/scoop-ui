"""Stage the Skia headers shipped by the graphics dependency of scoop.graphics.text."""

import hashlib
import json
import os
import re
import shutil
import subprocess
import tarfile
import tempfile
import tomllib
from pathlib import Path

REGISTRY = "https://registry.scoop-lang.org"
HEADERS = Path("native/headers/skia")


def download(version, work):
    if not re.fullmatch(r"[0-9]+\.[0-9]+\.[0-9]+", version):
        raise ValueError("Expected a concrete scoop.graphics version")
    curl = ["curl", "-fsSL", "--retry", "4"]
    index = json.loads(
        subprocess.check_output(
            [*curl, f"{REGISTRY}/packages/scoop/scoop.graphics.json"]
        )
    )
    path = f"archives/scoop/scoop.graphics/{version}.tar.zst"
    matches = [
        row
        for row in index["versions"]
        if row["version"] == version and row["archive"] == path and not row["yanked"]
    ]
    if len(matches) != 1:
        raise ValueError(f"Expected one published scoop.graphics {version}")
    archive = work / "source.tar.zst"
    subprocess.run([*curl, "-o", archive, f"{REGISTRY}/{path}"], check=True)
    with archive.open("rb") as stream:
        if hashlib.file_digest(stream, "sha256").hexdigest() != matches[0]["sha256"]:
            raise ValueError("Corrupt scoop.graphics source archive")
    print(f"Reusing scoop.graphics {version} headers from {path}")
    return archive


def stage(archive, work, plan, native):
    if not all(r["recipes"] == ["skia"] for r in plan["matrix"]["include"]):
        raise ValueError("Unexpected native inputs for the text library")
    source = work / "source.tar"
    subprocess.run(["zstd", "-dq", archive, "-o", source], check=True)
    with tarfile.open(source) as bundle:
        for item in bundle:
            if item.isfile() and (
                item.name == "Cone.toml" or Path(item.name).is_relative_to(HEADERS)
            ):
                bundle.extract(item, work, filter="data")
    manifest = tomllib.loads((work / "Cone.toml").read_text(encoding="utf-8"))
    # Identical trees are stored just once. The directory name alone cannot identify the target.
    for target in plan["targets"]:
        paths = [
            Path(entry["path"])
            for entry in manifest["native"]["include"]
            if isinstance(entry, dict)
            and entry.get("when") == plan["facts"][target]
            and Path(entry["path"]).parent == HEADERS
        ]
        if (
            len(paths) != 1
            or not (work / paths[0] / "include/core/SkCanvas.h").is_file()
        ):
            raise ValueError(f"Missing or ambiguous Skia headers for {target}")
        shutil.copytree(
            work / paths[0], native / target / "include/skia", copy_function=os.link
        )


if __name__ == "__main__":
    plan = json.loads(os.environ["CONE_PLAN"])
    manifest = Path("project") / plan["path"] / "Cone.toml"
    deps = tomllib.loads(manifest.read_text(encoding="utf-8"))["dependencies"]
    with tempfile.TemporaryDirectory(dir=".") as temp:
        work = Path(temp)
        stage(download(deps["scoop:scoop.graphics"], work), work, plan, Path("native"))
