"""Verify text extraction, geometry and both raster and vector PDF content on Linux."""

import sys
import unicodedata

import pymupdf


def check(path):
    with pymupdf.open(path) as document:
        if len(document) != 2:
            raise ValueError(f"Expected 2 pages, got {len(document)}")
        for index, expected in enumerate(("First office 是", "Second é")):
            page = document[index]
            if page.rect != pymupdf.Rect(0, 0, 300 + 50 * index, 180):
                raise ValueError(f"Unexpected media box on page {index}: {page.rect}")
            text = unicodedata.normalize("NFC", page.get_text().strip())
            if text != expected:
                raise ValueError(f"Unexpected text on page {index}: {text!r}")
            if not page.get_images() or not page.get_drawings():
                raise ValueError(f"Missing vector or raster artwork on page {index}")
            pixels = page.get_pixmap()
            if max(pixels.pixel(25, 96)) >= 26:
                raise ValueError(f"Missing black path on page {index}")
            red, green, blue = pixels.pixel(60, 120)
            if red <= 229 or max(green, blue) >= 77:
                raise ValueError(f"Missing red image on page {index}")


if __name__ == "__main__":
    check(sys.argv[1])
