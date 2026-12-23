"""Exercise SDK selection, verification and installation without a compiler or network."""

import hashlib
import io
import json
import os
import subprocess
import sys
import tarfile
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

import tomllib

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

import build_skia
import prepare_ui_support as support
import update_ui_support as update

SCRIPTS = Path(__file__).resolve().parents[1]
TARGET = "aarch64-apple-darwin"
LIBRARY = "libscoop_skia.a"
HEADER = "include/skia/" + build_skia.HEADERS[0]


class SdkTests(unittest.TestCase):
    def setUp(self):
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.root = Path(directory.name)
        self.work = self.root / "build"
        self.prefix = self.root / "sysroot"
        self.dist = self.root / "dist"
        self.dist.mkdir()

    def archive(self, component="skia", target=TARGET, *, omit=None, link=False, escape=False):
        identity = {"schema": 1, "component": component, "target": target}
        path = self.dist / f"{component}-{target}.tar.xz"
        members = {
            "support.json": json.dumps(identity).encode(),
            LIBRARY: b"!<arch>\n" + component.encode(),
            **{"include/skia/" + key: b"header" for key in build_skia.HEADERS},
        }
        if escape:
            members["../../escape"] = b"bad"
        with tarfile.open(path, "w:xz", preset=0) as bundle:
            for name, data in members.items():
                if name != omit:
                    item = tarfile.TarInfo(name)
                    item.size = len(data)
                    bundle.addfile(item, io.BytesIO(data))
            if link:
                item = tarfile.TarInfo("include/skia/symlink")
                item.type = tarfile.SYMTYPE
                item.linkname = LIBRARY
                bundle.addfile(item)
        return path

    def cli(self, *options, target=TARGET, success=True):
        env = {**os.environ, "SCOOP_UI_SUPPORT_DIR": str(self.dist)}
        result = subprocess.run(
            [
                sys.executable,
                "-E",
                "-s",
                SCRIPTS / "build_skia.py",
                "--target",
                target,
                "--prefix",
                self.prefix,
                "--build-dir",
                self.work,
                "--offline",
                *options,
            ],
            cwd=self.root,
            capture_output=True,
            text=True,
            env=env,
        )
        self.assertEqual(result.returncode == 0, success, result.stderr)
        return result.stderr

    def test_legacy_invocation_and_shared_prefix(self):
        self.archive()
        sibling = self.prefix / "include/gtk/gtk.h"
        sibling.parent.mkdir(parents=True)
        sibling.write_text("gtk")
        self.cli("--gn", "missing", "--cc", "absent", "--jobs", "2")
        self.assertEqual((self.prefix / HEADER).read_bytes(), b"header")
        self.assertEqual((self.prefix / LIBRARY).read_bytes(), b"!<arch>\nskia")
        (self.prefix / HEADER).unlink()
        self.cli()
        self.assertTrue((self.prefix / HEADER).is_file())
        self.assertEqual(sibling.read_text(), "gtk")

    def test_wasm_variants_do_not_alias(self):
        for component in ("skia", "skia-webgpu"):
            self.archive(component, build_skia.WASM)
        self.cli("--webgpu", target=build_skia.WASM)
        self.assertTrue((self.prefix / LIBRARY).read_bytes().endswith(b"skia-webgpu"))
        self.cli(target=build_skia.WASM)
        self.assertTrue((self.prefix / LIBRARY).read_bytes().endswith(b"skia"))
        self.assertIn("--webgpu requires", self.cli("--webgpu", success=False))

    def test_missing_or_wrong_input_keeps_previous_installation(self):
        self.archive()
        self.cli()
        self.archive(omit=HEADER)
        self.assertIn("Missing SDK header", self.cli(success=False))
        bad = self.archive("skia-webgpu", build_skia.WASM)
        bad.replace(self.dist / f"skia-{TARGET}.tar.xz")
        self.assertIn("identity mismatch", self.cli(success=False))
        self.assertEqual((self.prefix / HEADER).read_bytes(), b"header")
        self.assertEqual((self.prefix / LIBRARY).read_bytes(), b"!<arch>\nskia")

    def test_rejects_links_and_parent_paths(self):
        for kwargs in [{"link": True}, {"escape": True}]:
            with self.subTest(**kwargs):
                self.archive(**kwargs)
                self.cli(success=False)
                self.assertFalse((self.root / "escape").exists())
                self.assertFalse((self.prefix / LIBRARY).exists())

    def test_official_download_is_pinned_even_on_cache_hits(self):
        name = f"skia-{TARGET}.tar.xz"
        content = b"verified"
        expected = hashlib.sha256(content).hexdigest()
        lock = self.root / "lock.toml"
        lock.write_text(f'tag = "v1.0.0"\n[sha256]\n"{name}" = "{expected}"\n')
        with patch.object(support, "LOCK", lock), patch("subprocess.run") as run:
            with self.assertRaises(FileNotFoundError):
                support.obtain(name, self.work, None, True)
            run.assert_not_called()
            run.side_effect = lambda cmd, **kwargs: Path(cmd[-2]).write_bytes(b"bad")
            with self.assertRaisesRegex(ValueError, "SHA-256"):
                support.obtain(name, self.work, None, False)
            self.assertFalse(list(self.work.rglob(name)))
            run.side_effect = lambda cmd, **kwargs: Path(cmd[-2]).write_bytes(content)
            archive = support.obtain(name, self.work, None, False)
            self.assertEqual(archive.read_bytes(), content)
            self.assertEqual(run.call_args.args[0][-1], f"{support.RELEASES}/v1.0.0/{name}")
            run.reset_mock()
            self.assertEqual(support.obtain(name, self.work, None, True), archive)
            archive.write_bytes(b"corrupt")
            with self.assertRaisesRegex(ValueError, "SHA-256"):
                support.obtain(name, self.work, None, False)
            run.assert_not_called()

    def test_local_checksum_failure_never_falls_back(self):
        path = self.archive()
        (self.dist / "SHA256SUMS").write_text("0" * 64 + "  " + path.name + "\n")
        self.assertIn("SHA-256", self.cli(success=False))
        self.assertFalse((self.prefix / LIBRARY).exists())

    def test_pin_update_only_selects_complete_graphics_sets(self):
        checksum = hashlib.sha256(b"local fixture").hexdigest()
        lines = [f"{checksum}  {name}" for name in sorted(update.expected())]
        extra = f"{checksum}  pdfium-{TARGET}.tar.xz"
        data = tomllib.loads(update.render("v1.2.3", "\n".join([*lines, extra])))
        self.assertEqual(set(data["sha256"]), update.expected())
        for broken in [
            lines[:-1],
            [*lines, lines[0]],
            ["bad  name"],
            [*lines, extra.replace("pdfium", "skia-other")],
        ]:
            with self.assertRaises(ValueError):
                update.render("v1.2.3", "\n".join(broken))

    def test_graphics_manifest_matches_release_lock(self):
        lock = tomllib.loads(support.LOCK.read_text(encoding="ascii"))
        self.assertRegex(lock["tag"], update.TAG)
        self.assertEqual(set(lock["sha256"]), update.expected())
        for value in lock["sha256"].values():
            self.assertRegex(value, "^[a-f0-9]{64}$")
