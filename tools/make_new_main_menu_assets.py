#!/usr/bin/env python3
"""Generates the New Main Menu atlas and nine-slice GUI textures.

Sources live in resources/newmainmenu/source; outputs are staged under
resources/newmainmenu/assets so they can be copied into assets.pak.
"""
from PIL import Image, ImageDraw
import os
import numpy as np

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(ROOT, "resources", "newmainmenu", "source")
OUT = os.path.join(ROOT, "resources", "newmainmenu", "assets")
GUI_OUT = os.path.join(OUT, "gui", "newmainmenu")
LEGACY_OUT = os.path.join(OUT, "legacy")
os.makedirs(GUI_OUT, exist_ok=True)
os.makedirs(LEGACY_OUT, exist_ok=True)


def make_icon_atlas():
    strip = Image.open(os.path.join(SRC, "icons_strip.png")).convert("RGBA")
    alpha = np.array(strip.getchannel("A"))
    cols = (alpha > 8).any(axis=0)
    runs, start = [], None
    for i, on in enumerate(cols):
        if on and start is None:
            start = i
        elif not on and start is not None:
            runs.append((start, i - 1))
            start = None
    if start is not None:
        runs.append((start, len(cols) - 1))
    if len(runs) != 5:
        raise SystemExit(f"expected 5 icon columns, found {len(runs)}: {runs}")

    # 512x64: five 96x64 slots, with a 64x64 visual cell inside each one.
    # Every visible glyph is normalized to the same 44 px HEIGHT; the wider
    # 96 px slot gives the two-face and shirt/hanger art enough room without
    # shrinking their height.
    atlas = Image.new("RGBA", (512, 64), (0, 0, 0, 0))
    for index, (x0, x1) in enumerate(runs):
        icon = strip.crop((x0, 0, x1 + 1, strip.height))
        a = np.array(icon.getchannel("A"))
        ys, xs = np.where(a > 32)
        if len(xs) == 0:
            continue
        icon = icon.crop((int(xs.min()), int(ys.min()), int(xs.max()) + 1, int(ys.max()) + 1))
        scale = min(44.0 / icon.height, 64.0 / icon.width)
        size = (max(1, round(icon.width * scale)), max(1, round(icon.height * scale)))
        icon = icon.resize(size, Image.LANCZOS)
        cell_x = index * 96 + 16
        x = cell_x + (64 - size[0]) // 2
        y = (64 - size[1]) // 2
        atlas.alpha_composite(icon, (x, y))
    atlas.save(os.path.join(GUI_OUT, "icons.png"), optimize=True)
    return runs


def vertical_gradient(size, top, middle, bottom):
    img = Image.new("RGBA", (size, size), (0, 0, 0, 0))
    px = img.load()
    for y in range(size):
        t = y / max(1, size - 1)
        if t < 0.5:
            k = t * 2.0
            c = tuple(round(top[i] * (1 - k) + middle[i] * k) for i in range(3))
        else:
            k = (t - 0.5) * 2.0
            c = tuple(round(middle[i] * (1 - k) + bottom[i] * k) for i in range(3))
        for x in range(size):
            px[x, y] = (*c, 255)
    return img


def panel(size, radius, top, middle, bottom, border=1, highlight=None):
    img = Image.new("RGBA", (size, size), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    # Rounded dark outline; the inner rounded rect carries the gradient.
    d.rounded_rectangle((0, 0, size - 1, size - 1), radius=radius, fill=(0, 0, 0, 255))
    inner = vertical_gradient(size, top, middle, bottom)
    mask = Image.new("L", (size, size), 0)
    ImageDraw.Draw(mask).rounded_rectangle(
        (border, border, size - 1 - border, size - 1 - border),
        radius=max(0, radius - border), fill=255)
    img.paste(inner, (0, 0), mask)
    if highlight is not None:
        # One-pixel top bevel inside the outline.
        for x in range(border + radius, size - border - radius):
            img.putpixel((x, border), (*highlight, 255))
    return img


def focused_panel(size, radius, top, middle, bottom):
    img = Image.new("RGBA", (size, size), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    d.rounded_rectangle((0, 0, size - 1, size - 1), radius=radius, fill=(0, 0, 0, 255))
    d.rounded_rectangle((1, 1, size - 2, size - 2), radius=max(0, radius - 1), fill=(74, 180, 48, 255))
    inner = vertical_gradient(size, top, middle, bottom)
    mask = Image.new("L", (size, size), 0)
    ImageDraw.Draw(mask).rounded_rectangle((2, 2, size - 3, size - 3),
                                           radius=max(0, radius - 2), fill=255)
    img.paste(inner, (0, 0), mask)
    return img


def make_nine_slices():
    # Tab bar / selected tab / player card: 24x24, four-pixel border.
    panel(24, 3, (206, 206, 206), (160, 160, 160), (104, 104, 104),
          highlight=(236, 236, 236)).save(os.path.join(GUI_OUT, "tabbar.png"), optimize=True)
    panel(24, 3, (101, 188, 72), (62, 145, 42), (38, 105, 26),
          highlight=(139, 218, 108)).save(os.path.join(GUI_OUT, "tab_selected.png"), optimize=True)
    panel(24, 2, (58, 58, 62), (40, 40, 44), (28, 28, 32), border=1,
          highlight=(96, 96, 102)).save(os.path.join(GUI_OUT, "player_card.png"), optimize=True)
    focused_panel(24, 2, (58, 58, 62), (40, 40, 44), (28, 28, 32)).save(
        os.path.join(GUI_OUT, "player_card_focus.png"), optimize=True)

    # The stone panel behind Play/Exit.
    panel(32, 4, (76, 76, 76), (43, 43, 43), (22, 22, 22), border=2,
          highlight=(110, 110, 110)).save(os.path.join(GUI_OUT, "play_panel.png"), optimize=True)

    # Buttons: 24x24, four-pixel border.
    panel(24, 4, (101, 188, 72), (62, 145, 42), (38, 105, 26),
          highlight=(139, 218, 108)).save(os.path.join(GUI_OUT, "button_play.png"), optimize=True)
    panel(24, 4, (211, 211, 211), (164, 164, 164), (110, 110, 110),
          highlight=(238, 238, 238)).save(os.path.join(GUI_OUT, "button_exit.png"), optimize=True)

    # Small down chevron for the player card.
    arrow = Image.new("RGBA", (12, 8), (0, 0, 0, 0))
    d = ImageDraw.Draw(arrow)
    # Dark outline then light core, pixel-art style.
    d.line([(1, 2), (6, 6), (10, 2)], fill=(0, 0, 0, 255), width=3)
    d.line([(2, 2), (6, 5), (9, 2)], fill=(224, 224, 224, 255), width=1)
    arrow.save(os.path.join(GUI_OUT, "arrow_down.png"), optimize=True)


def make_welcome_assets():
    # The first-run welcome modal uses the three screenshots shipped with the
    # mock-up. Keep them small: at 640x448 they are drawn under 140 px wide.
    for source, target, max_size in (
        ("welcome_blocks.png", "welcome_blocks.png", (256, 204)),
        ("welcome_copper.jpg", "welcome_copper.png", (256, 160)),
        ("welcome_netherite.webp", "welcome_netherite.png", (256, 144)),
    ):
        img = Image.open(os.path.join(SRC, source)).convert("RGBA")
        img.thumbnail(max_size, Image.LANCZOS)
        img.save(os.path.join(GUI_OUT, target), optimize=True)

    panel(24, 3, (178, 178, 182), (122, 122, 128), (72, 72, 78), border=1,
          highlight=(220, 220, 224)).save(os.path.join(GUI_OUT, "welcome_panel.png"),
                                          optimize=True)


def copy_legacy_logos():
    for source, target in (("legacy_logo1.png", "logo1.png"),
                           ("legacy_logo2.png", "logo2.png")):
        img = Image.open(os.path.join(SRC, source)).convert("RGBA")
        img.save(os.path.join(LEGACY_OUT, target), optimize=True)


def main():
    runs = make_icon_atlas()
    make_nine_slices()
    make_welcome_assets()
    copy_legacy_logos()
    with open(os.path.join(GUI_OUT, "manifest.txt"), "w", encoding="utf-8") as f:
        f.write("icons.png: 512x64, five 96x64 slots; 64x64 visual cells at x=16,112,208,304,400\n")
        for i, run in enumerate(runs):
            f.write(f"icon {i}: source columns {run[0]}..{run[1]}\n")
        f.write("tabbar.png: 24x24, border 4\n")
        f.write("tab_selected.png: 24x24, border 4\n")
        f.write("player_card.png: 24x24, border 4\n")
        f.write("player_card_focus.png: 24x24, border 4 (green focus frame)\n")
        f.write("play_panel.png: 32x32, border 5\n")
        f.write("button_play.png: 24x24, border 4\n")
        f.write("button_exit.png: 24x24, border 4\n")
        f.write("arrow_down.png: 12x8, no nine-slice\n")
        f.write("welcome_panel.png: 24x24, border 4\n")
        f.write("welcome_blocks.png / welcome_copper.png / welcome_netherite.png: modal art\n")
    print("wrote", OUT)


if __name__ == "__main__":
    main()
