#!/usr/bin/env python3
"""Convert the raw IBM VGA 8x16 font (256 glyphs x 16 bytes) into a C table."""
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
RAW = ROOT / "src" / "vga8x16.f16"
OUT = ROOT / "src" / "font_vga8x16.c"


def main() -> int:
    data = RAW.read_bytes()
    if len(data) != 4096:
        raise SystemExit(f"expected 4096 bytes, got {len(data)}")
    lines = [
        "/* IBM VGA 8x16 text-mode font, 256 CP437 glyphs, 16 bytes each.",
        " * Source: IBM VGA BIOS font via the vga-text-mode-fonts collection",
        " * (FONTS/PC-IBM/VGA8.F16); public-domain IBM PC bitmap font data. */",
        '#include "font_vga8x16.h"',
        "",
        "const unsigned char font_vga8x16[256][16] = {",
    ]
    for i in range(256):
        row = data[i * 16:(i + 1) * 16]
        body = ",".join(f"0x{b:02X}" for b in row)
        lines.append(f"    [{i:3d}] = {{{body}}},")
    lines.append("};")
    lines.append("")
    OUT.write_text("\n".join(lines))
    print(f"wrote {OUT} ({OUT.stat().st_size} bytes)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
