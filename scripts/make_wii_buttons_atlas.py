#!/usr/bin/env python3
"""Build the 4x4 Wii control-prompt atlas from Kenney Input Prompts.

The game intentionally reads /gui/buttons_wii.png from loose data/ rather than
assets.pak: a pak prepared for another console stays byte-identical, and the
Wii-only artwork can be updated without repacking it.

Usage:
    python scripts/make_wii_buttons_atlas.py <kenney-nintendo-wii-dir> [output.png]

The source pack (Input Prompts 1.5, Kenney, CC0) uses 128x128 "Double" icons.
Each icon is trimmed of its transparent margin, fitted into a 60x60 box inside
its 64x64 atlas cell and centred. That matches the PS2 atlas footprint and the
renderer's 12x12 draw size.
"""

from pathlib import Path
import sys

from PIL import Image

CELL = 64
ATLAS_SIZE = CELL * 4
ICON_BOX = 60

# Cell order must stay in sync with the Wii table in ControlIcon.cpp.
ICONS = [
    "wii_button_1.png",        # 0
    "wii_button_2.png",        # 1
    "wii_button_a.png",        # 2
    "wii_button_b.png",        # 3
    "wii_dpad.png",            # 4
    "wii_button_l.png",        # 5
    "wii_button_r.png",        # 6
    "wii_button_minus.png",    # 7
    "wii_button_plus.png",     # 8
    "wii_button_z.png",        # 9 (Z / Nunchuk Z)
    "wii_button_x.png",        # 10
    "wii_button_y.png",        # 11
    "wii_button_c.png",        # 12 (Nunchuk C)
    "wii_button_zl.png",       # 13
    "wii_button_zr.png",       # 14
    "wii_button_home.png",     # 15
]


def main() -> int:
    if len(sys.argv) < 2:
        print(__doc__.strip())
        return 1

    source = Path(sys.argv[1])
    if not source.is_dir():
        raise SystemExit(f"Kenney Wii prompt directory not found: {source}")
    double = source / "Double"
    if not double.is_dir():
        double = source / "Default"

    atlas = Image.new("RGBA", (ATLAS_SIZE, ATLAS_SIZE), (0, 0, 0, 0))
    for cell, filename in enumerate(ICONS):
        path = double / filename
        if not path.is_file():
            raise SystemExit(f"Missing source icon: {path}")

        icon = Image.open(path).convert("RGBA")
        bounds = icon.getbbox()
        if bounds is None:
            raise SystemExit(f"Source icon is empty: {path}")
        icon = icon.crop(bounds)

        scale = min(ICON_BOX / icon.width, ICON_BOX / icon.height)
        size = (max(1, round(icon.width * scale)), max(1, round(icon.height * scale)))
        icon = icon.resize(size, Image.Resampling.LANCZOS)

        cell_x = (cell % 4) * CELL
        cell_y = (cell // 4) * CELL
        x = cell_x + (CELL - icon.width) // 2
        y = cell_y + (CELL - icon.height) // 2
        atlas.alpha_composite(icon, (x, y))

    output = Path(sys.argv[2]) if len(sys.argv) > 2 else Path("src/wii/assets/gui/buttons_wii.png")
    output.parent.mkdir(parents=True, exist_ok=True)
    atlas.save(output, "PNG", optimize=True)
    print(f"Wrote {output} ({ATLAS_SIZE}x{ATLAS_SIZE}, 4x4 cells)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
