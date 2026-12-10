"""Builds Steam capsules, library art and icons from real in-game screenshots plus the text logo."""
import os
from PIL import Image, ImageDraw, ImageEnhance, ImageFilter

from make_logo import make_logo

HERE = os.path.dirname(os.path.abspath(__file__))
SHOTS = os.path.join(HERE, "..", "..", "Saved", "StoreScreenshots")
OUT = os.path.join(HERE, "out")
FONT_DIR = os.path.join(HERE, "fonts")


def shot(name):
    return Image.open(os.path.join(SHOTS, name + ".png")).convert("RGB")


def cover(img, size, focus=(0.5, 0.5)):
    """Scale to fill size, then crop around focus (fractions of the image)."""
    tw, th = size
    s = max(tw / img.width, th / img.height)
    img = img.resize((round(img.width * s), round(img.height * s)), Image.LANCZOS)
    x = min(max(int(img.width * focus[0] - tw / 2), 0), img.width - tw)
    y = min(max(int(img.height * focus[1] - th / 2), 0), img.height - th)
    return img.crop((x, y, x + tw, y + th))


def grade(img):
    img = ImageEnhance.Contrast(img).enhance(1.08)
    return ImageEnhance.Color(img).enhance(1.1)


def shade(img, side="bottom", strength=0.75, reach=0.55):
    """Dark gradient so the logo reads on busy art."""
    w, h = img.size
    g = Image.new("L", (w, h), 0)
    d = ImageDraw.Draw(g)
    n = h if side in ("bottom", "top") else w
    for i in range(n):
        t = i / n
        if side in ("bottom", "right"):
            t = 1 - t
        a = int(255 * strength * max(0, 1 - t / reach))
        if side in ("bottom", "top"):
            d.line([(0, i), (w, i)], fill=a)
        else:
            d.line([(i, 0), (i, h)], fill=a)
    dark = Image.new("RGB", (w, h), (8, 14, 20))
    return Image.composite(dark, img, g)


def place_logo(img, width_frac, anchor="bottom", margin=0.06):
    w, h = img.size
    logo = make_logo(height=600)
    lw = int(w * width_frac)
    logo = logo.resize((lw, int(logo.height * lw / logo.width)), Image.LANCZOS)
    x = (w - logo.width) // 2
    y = h - logo.height - int(h * margin) if anchor == "bottom" else (h - logo.height) // 2
    out = img.convert("RGBA")
    out.alpha_composite(logo, (x, y))
    return out.convert("RGB")


def save(img, name):
    img.save(os.path.join(OUT, name), optimize=True)
    print(name, img.size)


def main():
    os.makedirs(OUT, exist_ok=True)
    city = grade(shot("island2"))
    factory = grade(shot("factory"))
    street = grade(shot("street"))

    # Store capsules
    save(place_logo(shade(cover(city, (920, 430), (0.5, 0.45))), 0.78), "header_capsule_920x430.png")
    save(place_logo(shade(cover(city, (462, 174), (0.5, 0.45)), strength=0.6, reach=1.0), 0.86, "center"),
         "small_capsule_462x174.png")
    save(place_logo(shade(cover(city, (1232, 706), (0.5, 0.45))), 0.66), "main_capsule_1232x706.png")
    save(place_logo(shade(cover(factory, (748, 896), (0.55, 0.5))), 0.86), "vertical_capsule_748x896.png")
    bg = cover(city, (1438, 810)).filter(ImageFilter.GaussianBlur(3))
    save(ImageEnhance.Brightness(bg).enhance(0.55), "page_background_1438x810.png")

    # Library assets
    save(place_logo(shade(cover(street, (600, 900), (0.3, 0.5))), 0.88), "library_capsule_600x900.png")
    save(place_logo(shade(cover(city, (920, 430), (0.5, 0.45))), 0.78), "library_header_920x430.png")
    save(grade(cover(city, (3840, 1240), (0.5, 0.42))), "library_hero_3840x1240.png")
    logo = make_logo(height=600)
    lw = 1200
    logo = logo.resize((lw, int(logo.height * lw / logo.width)), Image.LANCZOS)
    canvas = Image.new("RGBA", (1280, 720), (0, 0, 0, 0))
    canvas.alpha_composite(logo, ((1280 - lw) // 2, (720 - logo.height) // 2))
    save(canvas, "library_logo_1280x720.png")

    # Icons: amber "F" mark on dark ground
    from PIL import ImageFont
    f = ImageFont.truetype(os.path.join(FONT_DIR, "BarlowCondensed-Black.ttf"), 200)
    icon = Image.new("RGB", (256, 256), (15, 27, 36))
    d = ImageDraw.Draw(icon)
    bb = d.textbbox((0, 0), "F", font=f)
    d.text(((256 - (bb[2] - bb[0])) / 2 - bb[0], (256 - (bb[3] - bb[1])) / 2 - bb[1]), "F",
           font=f, fill=(245, 165, 36), stroke_width=6, stroke_fill=(8, 12, 16))
    save(icon.resize((184, 184), Image.LANCZOS), "community_icon_184x184.jpg")
    icon.save(os.path.join(OUT, "client_icon.ico"), sizes=[(16, 16), (32, 32), (48, 48), (256, 256)])
    icon.resize((32, 32), Image.LANCZOS).save(os.path.join(OUT, "client_icon_32x32.tga"))
    print("icons ok")


if __name__ == "__main__":
    main()
