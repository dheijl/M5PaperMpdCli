#!/usr/bin/env python3
# Copyright (c) 2026 @dheijl
# SPDX-License-Identifier: MIT
"""Generate anti-aliased VLW fonts (LovyanGFX / M5GFX / TFT_eSPI "smooth fonts")
with a European character set from TrueType fonts.

Glyphs come from a primary font. Optionally, code points the primary font
lacks are taken from a fallback font, scaled so that both have the same
capital height, and some ranges can be forced to the fallback font (Greek,
Cyrillic and typographic punctuation, which are full-width in Japanese fonts).
Typographic punctuation is only included when a fallback font is given.

The MPD fonts of this project are made from IPAex Gothic alone (the design
of M5GFX's lgfxJapanGothicP_* fonts, which were made from the same TTF at
72 dpi, so 1 pt = 1 px), so that they are covered by a single license. The UI
replaces the characters IPAex Gothic lacks (see mpd_substitute() in
src/ui.cpp).

Requirements: Python 3 with freetype-py (pip install freetype-py), and
Pillow (pip install pillow) for --preview only.

Example (from the project root):

  python3 tools/make_vlw.py --font ipaexg.ttf \\
      --sizes 28 32 40 --name mpd_sans --out fonts --preview /tmp/preview.png

With a fallback font, e.g.:

      --fallback /usr/share/fonts/truetype/noto/NotoSans-Regular.ttf

VLW format (all integers 32 bit big-endian):
  header : glyph count, version (11), font size, 0, ascent, descent
  glyphs : per glyph, sorted by code point:
           code point, height, width, x advance, dY (top of the bitmap above
           the baseline), dX (left of the bitmap from the cursor), 0
  bitmaps: per glyph, width * height bytes of 8-bit alpha, in glyph order
"""

import argparse
import os
import struct
import sys

import freetype

# Latin-1 + Latin Extended-A cover all Western, Northern, Central and
# South-Eastern European languages written in Latin script.
DEFAULT_RANGES = [
    (0x0020, 0x007E),  # ASCII
    (0x00A0, 0x00FF),  # Latin-1 supplement
    (0x0100, 0x017F),  # Latin Extended-A
    (0x0192, 0x0192),  # florin
    (0x0218, 0x021B),  # Romanian S/T with comma below
    (0x02C6, 0x02C7),  # circumflex, caron
    (0x02D8, 0x02DD),  # breve, dot, ring, ogonek, tilde, double acute
    (0x0384, 0x038A),  # Greek (skipping unassigned code points)
    (0x038C, 0x038C),
    (0x038E, 0x03A1),
    (0x03A3, 0x03CE),
    (0x0400, 0x045F),  # Cyrillic
    (0x20AC, 0x20AC),  # euro
]

# typographic punctuation: added to the default ranges only with a fallback
# font (Japanese fonts draw these full-width)
DEFAULT_PUNCTUATION_RANGES = [
    (0x2013, 0x2014),  # en/em dash
    (0x2018, 0x201E),  # quotes
    (0x2020, 0x2022),  # daggers, bullet
    (0x2026, 0x2026),  # ellipsis
    (0x2030, 0x2030),  # per mille
    (0x2039, 0x203A),  # single guillemets
    (0x2122, 0x2122),  # trade mark
]

# taken from the fallback font even if the primary font has them: Japanese
# fonts draw these full-width or in a different style
DEFAULT_FALLBACK_RANGES = [
    (0x0384, 0x03CE),  # Greek
    (0x0400, 0x045F),  # Cyrillic
    (0x2013, 0x2014),  # en/em dash
    (0x2018, 0x201E),  # quotes
    (0x2020, 0x2022),  # daggers, bullet
    (0x2026, 0x2026),  # ellipsis
    (0x2030, 0x2030),  # per mille
    (0x2039, 0x203A),  # single guillemets
    (0x2122, 0x2122),  # trade mark
]

LOAD_FLAGS = freetype.FT_LOAD_RENDER | freetype.FT_LOAD_TARGET_LIGHT


def parse_ranges(text):
    """'20-7E,A0-17F' -> [(0x20, 0x7E), (0xA0, 0x17F)] (hex)"""
    ranges = []
    for part in text.split(","):
        part = part.strip()
        if not part:
            continue
        lo, _, hi = part.partition("-")
        ranges.append((int(lo, 16), int(hi or lo, 16)))
    return ranges


def in_ranges(cp, ranges):
    return any(lo <= cp <= hi for lo, hi in ranges)


def cap_height(face):
    face.load_char("H", LOAD_FLAGS)
    return face.glyph.bitmap_top


class Glyph:
    def __init__(self, cp, face):
        face.load_char(chr(cp), LOAD_FLAGS)
        g = face.glyph
        bm = g.bitmap
        self.cp = cp
        self.width = bm.width
        self.height = bm.rows
        self.advance = (g.advance.x + 32) >> 6
        self.dy = g.bitmap_top
        self.dx = g.bitmap_left
        rows = []
        for r in range(bm.rows):
            start = r * bm.pitch
            rows.append(bytes(bm.buffer[start:start + bm.width]))
        self.bitmap = b"".join(rows)
        if self.width > 255 or self.advance > 255 or not -128 <= self.dx <= 127:
            raise ValueError(f"U+{cp:04X}: glyph too large for VLW")


def build(primary_path, fallback_path, size, ranges, fallback_ranges):
    primary = freetype.Face(primary_path)
    primary.set_pixel_sizes(0, size)
    primary_cps = {cp for cp, _ in primary.get_chars()}

    fallback = fallback_cps = None
    if fallback_path:
        fallback = freetype.Face(fallback_path)
        # scale the fallback font to the capital height of the primary font
        fallback.set_pixel_sizes(0, size)
        fb_size = round(size * cap_height(primary) / max(1, cap_height(fallback)))
        fallback.set_pixel_sizes(0, fb_size)
        fallback_cps = {cp for cp, _ in fallback.get_chars()}

    glyphs, from_fallback, missing = [], [], []
    for lo, hi in ranges:
        for cp in range(lo, hi + 1):
            use_fallback = fallback is not None and cp in fallback_cps and (
                cp not in primary_cps or in_ranges(cp, fallback_ranges))
            if use_fallback:
                glyphs.append(Glyph(cp, fallback))
                from_fallback.append(cp)
            elif cp in primary_cps:
                glyphs.append(Glyph(cp, primary))
            else:
                missing.append(cp)
    glyphs.sort(key=lambda g: g.cp)  # LovyanGFX does a binary search

    by_cp = {g.cp: g for g in glyphs}
    ascent = by_cp[ord("d")].dy if ord("d") in by_cp else size
    descent = (by_cp[ord("p")].height - by_cp[ord("p")].dy) if ord("p") in by_cp else 0

    out = bytearray(struct.pack(">6i", len(glyphs), 11, size, 0, ascent, descent))
    for g in glyphs:
        out += struct.pack(">7i", g.cp, g.height, g.width, g.advance, g.dy, g.dx, 0)
    for g in glyphs:
        out += g.bitmap
    return bytes(out), glyphs, from_fallback, missing


def read_vlw(data):
    """parse a VLW file back (used for the preview, validates the output)"""
    count = struct.unpack_from(">i", data, 0)[0]
    ascent = struct.unpack_from(">i", data, 16)[0]
    pos, bm_pos, glyphs = 24, 24 + 28 * count, {}
    for _ in range(count):
        cp, h, w, adv, dy, dx, _ = struct.unpack_from(">7i", data, pos)
        glyphs[cp] = (h, w, adv, dy, dx, data[bm_pos:bm_pos + w * h])
        pos += 28
        bm_pos += w * h
    return glyphs, ascent


def preview(files, path):
    from PIL import Image

    lines = [
        "Café Brel - Ne me quitte pas · Björk · Dvořák: Rusalka",
        "Łódź, Kraków, Gdańsk · Mötley Crüe · Sigur Rós · İstanbul",
        "Willy ClassX — “Live” at Paléis 12 … 44.1 kHz | 24 bit",
        "Ελληνικά · Русский · Ærøskøbing · ĳsselmeer · Ştefan Ţară",
    ]
    rendered = []
    for f in files:
        with open(f, "rb") as fh:
            glyphs, ascent = read_vlw(fh.read())
        size = max(g[0] for g in glyphs.values())
        for text in lines:
            width = sum(glyphs.get(ord(c), (0, 0, size // 3))[2] for c in text) + 16
            img = Image.new("L", (width, size + size // 2), 0)
            x = 8
            for c in text:
                g = glyphs.get(ord(c))
                if g is None:
                    x += size // 3
                    continue
                h, w, adv, dy, dx, bm = g
                if w and h:
                    gi = Image.frombytes("L", (w, h), bm)
                    img.paste(gi, (x + dx, 4 + ascent + size // 6 - dy), gi)
                x += adv
            rendered.append(img)
    total = Image.new("RGB", (max(i.width for i in rendered),
                              sum(i.height for i in rendered)), (0, 51, 102))
    y = 0
    for img in rendered:
        total.paste((255, 165, 0), (0, y), img)
        y += img.height
    total.save(path)


def main():
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--font", required=True, help="primary TTF/OTF")
    ap.add_argument("--fallback", help="fallback TTF/OTF for missing glyphs")
    ap.add_argument("--sizes", type=int, nargs="+", required=True,
                    help="pixel sizes (em height)")
    ap.add_argument("--name", required=True, help="output base name")
    ap.add_argument("--out", default=".", help="output directory")
    ap.add_argument("--ranges", type=parse_ranges,
                    help="hex code point ranges, e.g. 20-7E,A0-17F "
                         "(default: European set, plus typographic "
                         "punctuation with --fallback)")
    ap.add_argument("--fallback-ranges", type=parse_ranges,
                    help="ranges always taken from the fallback font "
                         "(default: Greek, Cyrillic, typographic punctuation)")
    ap.add_argument("--preview", help="write a PNG preview of the generated fonts")
    args = ap.parse_args()

    ranges = args.ranges or (
        DEFAULT_RANGES + (DEFAULT_PUNCTUATION_RANGES if args.fallback else []))
    fallback_ranges = (args.fallback_ranges if args.fallback_ranges is not None
                       else DEFAULT_FALLBACK_RANGES)
    os.makedirs(args.out, exist_ok=True)
    files = []
    for size in args.sizes:
        data, glyphs, from_fb, missing = build(args.font, args.fallback, size,
                                               ranges, fallback_ranges)
        path = os.path.join(args.out, f"{args.name}_{size}.vlw")
        with open(path, "wb") as fh:
            fh.write(data)
        files.append(path)
        print(f"{path}: {len(glyphs)} glyphs ({len(from_fb)} from fallback), "
              f"{len(data)} bytes")
        if missing:
            print("  missing: " + "".join(chr(c) for c in missing), file=sys.stderr)
    if args.preview:
        preview(files, args.preview)
        print(f"preview: {args.preview}")


if __name__ == "__main__":
    main()
