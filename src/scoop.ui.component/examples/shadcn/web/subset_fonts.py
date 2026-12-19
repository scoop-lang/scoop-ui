"""Regenerate the checked-in Web Gallery fonts with uv run --with fonttools==4.69.1."""

import argparse
import hashlib
from pathlib import Path

from fontTools import subset
from fontTools.ttLib import TTFont

ROOT = Path(__file__).resolve().parent
# Source files and notices are listed in README.md.
FONTS = (
    (
        "DejaVuSans.ttf",
        "3fdf69cabf06049ea70a00b5919340e2ce1e6d02b0cc3c4b44fb6801bd1e0d22",
    ),
    (
        "NotoSansSC-Regular.otf",
        "faa6c9df652116dde789d351359f3d7e5d2285a2b2a1f04a2d7244df706d5ea9",
    ),
)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("originals", type=Path)
    args = parser.parse_args()
    corpus = "".join(
        p.read_text(encoding="utf-8") for p in (ROOT.parent / "src").rglob("*.scoop")
    )
    # Also exercise editing, combining characters, bidirectional text and substitution.
    needed = {ord(c) for c in corpus + "中文输入你好世界שלום😄�" if c.isprintable()}
    for name, digest in FONTS:
        path = args.originals / name
        if hashlib.sha256(path.read_bytes()).hexdigest() != digest:
            raise ValueError(f"unexpected source file {name}")
        with TTFont(path, recalcTimestamp=False) as font:
            options = subset.Options()
            options.layout_features = ["*"]
            builder = subset.Subsetter(options=options)
            builder.populate(unicodes=needed)
            builder.subset(font)
            needed.difference_update(font.getBestCmap())
            font.save(ROOT / "fonts" / ("Gallery-" + name))
    if needed:
        raise ValueError(f"missing glyphs {sorted(map(chr, needed))}")


if __name__ == "__main__":
    main()
