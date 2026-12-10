"""Builds the FallNight text logo (transparent PNG) from Barlow Condensed Black (SIL OFL)."""
import os
from PIL import Image, ImageDraw, ImageFilter, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
FONT = os.path.join(HERE, "fonts", "BarlowCondensed-Black.ttf")
WHITE = (244, 246, 248, 255)
AMBER = (245, 165, 36, 255)
OUTLINE = (12, 18, 24, 255)


def make_logo(height=600, path=None, shadow=True):
    font = ImageFont.truetype(FONT, height)
    parts = [("FALL", WHITE), ("NIGHT", AMBER)]
    gap = int(height * 0.02)
    widths = [font.getbbox(t)[2] - font.getbbox(t)[0] for t, _ in parts]
    top = min(font.getbbox(t)[1] for t, _ in parts)
    bottom = max(font.getbbox(t)[3] for t, _ in parts)
    stroke = max(4, height // 28)
    pad = stroke * 6
    w = sum(widths) + gap + pad * 2
    h = bottom - top + pad * 2
    text = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    d = ImageDraw.Draw(text)
    x = pad
    for (t, col), tw in zip(parts, widths):
        d.text((x - font.getbbox(t)[0], pad - top), t, font=font, fill=col,
               stroke_width=stroke, stroke_fill=OUTLINE)
        x += tw + gap
    # a thin amber bar under FALL, echoing a falling streak
    bar_y = h - pad + stroke
    d.rectangle([pad, bar_y, pad + widths[0], bar_y + stroke], fill=AMBER)
    # slight forward lean
    lean = 0.12
    text = text.transform((w + int(h * lean), h), Image.AFFINE,
                          (1, lean, -h * lean, 0, 1, 0), Image.BICUBIC)
    if shadow:
        a = text.split()[3].filter(ImageFilter.GaussianBlur(stroke * 2))
        sh = Image.new("RGBA", text.size, (0, 0, 0, 0))
        sh.putalpha(a.point(lambda v: int(v * 0.75)))
        out = Image.new("RGBA", text.size, (0, 0, 0, 0))
        out.alpha_composite(sh, (stroke, stroke * 2))
        out.alpha_composite(text)
        text = out
    text = text.crop(text.getbbox())
    if path:
        text.save(path)
    return text


if __name__ == "__main__":
    out = os.path.join(HERE, "out")
    os.makedirs(out, exist_ok=True)
    make_logo(path=os.path.join(out, "fallnight_logo.png"))
    make_logo(shadow=False, path=os.path.join(out, "fallnight_logo_noshadow.png"))
    print("ok")
