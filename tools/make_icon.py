"""生成 GomokuTrainer 应用图标（多尺寸 .ico + 256px png）。

用法：python tools/make_icon.py
输出：src/icons/app.ico、src/icons/app.png
"""

from pathlib import Path

from PIL import Image, ImageDraw, ImageFilter

OUT_DIR = Path(__file__).resolve().parent.parent / "src" / "icons"
SIZES = [16, 24, 32, 48, 64, 128, 256]
SCALE = 4


def rounded_mask(size: int, radius: int) -> Image.Image:
    mask = Image.new("L", (size, size), 0)
    d = ImageDraw.Draw(mask)
    d.rounded_rectangle((0, 0, size - 1, size - 1), radius=radius, fill=255)
    return mask


def make_master(size: int) -> Image.Image:
    s = size * SCALE
    img = Image.new("RGBA", (s, s), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)

    radius = int(s * 0.21)
    # 木质底色（上浅下深渐变）
    for y in range(s):
        t = y / (s - 1)
        r = int(0xF2 + (0xD9 - 0xF2) * t)
        g = int(0xDD + (0xB6 - 0xDD) * t)
        b = int(0xAF + (0x76 - 0xAF) * t)
        d.line([(0, y), (s, y)], fill=(r, g, b, 255))

    # 顶部高光
    gloss = Image.new("RGBA", (s, s), (0, 0, 0, 0))
    gd = ImageDraw.Draw(gloss)
    gd.ellipse((-s * 0.35, -s * 0.62, s * 1.35, s * 0.42), fill=(255, 255, 255, 46))
    img = Image.alpha_composite(img, gloss)
    d = ImageDraw.Draw(img)

    # 网格（5x5）
    line_color = (0x6f, 0x55, 0x2f, 220)
    width = max(2, int(s * 0.015))
    margin = s * 0.17
    span = s - 2 * margin
    for i in range(5):
        p = margin + span * i / 4
        d.line([(margin, p), (s - margin, p)], fill=line_color, width=width)
        d.line([(p, margin), (p, s - margin)], fill=line_color, width=width)
    d.rectangle((margin, margin, s - margin, s - margin), outline=line_color, width=width)

    # 星位
    cx = cy = s / 2
    r_star = s * 0.028
    d.ellipse((cx - r_star, cy - r_star, cx + r_star, cy + r_star), fill=(0x5f, 0x46, 0x24, 255))

    # 棋子：黑子左上、白子右下，沿对角线
    stone_r = s * 0.148
    pts = [
        (margin + span * 0.25, margin + span * 0.25, "black"),
        (margin + span * 0.75, margin + span * 0.75, "white"),
    ]
    for px, py, kind in pts:
        # 阴影
        sh = Image.new("RGBA", (s, s), (0, 0, 0, 0))
        sd = ImageDraw.Draw(sh)
        sd.ellipse((px - stone_r + s * 0.012, py - stone_r + s * 0.022,
                    px + stone_r + s * 0.012, py + stone_r + s * 0.022), fill=(0, 0, 0, 70))
        sh = sh.filter(ImageFilter.GaussianBlur(s * 0.012))
        img = Image.alpha_composite(img, sh)
        d = ImageDraw.Draw(img)

        if kind == "black":
            base = (0x1c, 0x1c, 0x1c, 255)
            d.ellipse((px - stone_r, py - stone_r, px + stone_r, py + stone_r), fill=base)
            hl = Image.new("RGBA", (s, s), (0, 0, 0, 0))
            hd = ImageDraw.Draw(hl)
            hd.ellipse((px - stone_r * 0.62, py - stone_r * 0.66,
                        px + stone_r * 0.08, py - stone_r * 0.02), fill=(255, 255, 255, 70))
            hl = hl.filter(ImageFilter.GaussianBlur(s * 0.010))
            img = Image.alpha_composite(img, hl)
        else:
            base = (0xf7, 0xf7, 0xf4, 255)
            edge = (0x8d, 0x8d, 0x8d, 255)
            d.ellipse((px - stone_r, py - stone_r, px + stone_r, py + stone_r),
                      fill=base, outline=edge, width=max(2, int(s * 0.012)))
            hl = Image.new("RGBA", (s, s), (0, 0, 0, 0))
            hd = ImageDraw.Draw(hl)
            hd.ellipse((px - stone_r * 0.58, py - stone_r * 0.66,
                        px - stone_r * 0.02, py - stone_r * 0.10), fill=(255, 255, 255, 190))
            hl = hl.filter(ImageFilter.GaussianBlur(s * 0.008))
            img = Image.alpha_composite(img, hl)
        d = ImageDraw.Draw(img)

    # 最后一手红点（白子上）
    wx, wy = pts[1][0], pts[1][1]
    rr = s * 0.030
    d.ellipse((wx - rr, wy - rr, wx + rr, wy + rr), fill=(0xdc, 0x44, 0x44, 255))

    # 圆角裁切
    mask = rounded_mask(s, radius)
    out = Image.new("RGBA", (s, s), (0, 0, 0, 0))
    out.paste(img, (0, 0), mask)
    return out


def main() -> None:
    OUT_DIR.mkdir(parents=True, exist_ok=True)
    master = make_master(256)
    frames = []
    for sz in SIZES:
        frames.append(master.resize((sz, sz), Image.LANCZOS))

    ico_path = OUT_DIR / "app.ico"
    frames[-1].save(ico_path, format="ICO", sizes=[(s, s) for s in SIZES], append_images=frames[:-1])
    master.resize((256, 256), Image.LANCZOS).save(OUT_DIR / "app.png")
    print("written:", ico_path, "and app.png")


if __name__ == "__main__":
    main()
