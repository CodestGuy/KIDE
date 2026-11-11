"""Add the soft studio shadow and build white-background comparisons."""
import os

from PIL import Image, ImageDraw, ImageFilter, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
RAW = os.path.join(HERE, "final_raw")
FINAL = os.path.join(HERE, "final")
CAND = os.path.join(HERE, "candidates")
PROJECT = os.path.dirname(os.path.dirname(os.path.dirname(HERE)))
ASSETS = os.path.join(PROJECT, "qml", "components", "ac", "assets")
os.makedirs(FINAL, exist_ok=True)
os.makedirs(CAND, exist_ok=True)

COLORS = ["gray", "red", "orange", "yellow", "green", "teal", "blue",
          "purple", "black"]


def with_shadow(src):
    # The Blender camera renders the point down; rotate only the star body
    # before adding the screen-space shadow so the final point is up and the
    # shadow still falls to the lower-right.
    star = Image.open(src).convert("RGBA").rotate(180, expand=False)
    alpha = star.getchannel("A")
    shadow = Image.new("RGBA", star.size, (0, 0, 0, 0))
    # Broad, restrained drop shadow.
    broad = Image.new("L", star.size, 0)
    broad.paste(alpha, (18, 24))
    broad = broad.filter(ImageFilter.GaussianBlur(28))
    broad = broad.point(lambda v: int(v * 0.20))
    shadow.putalpha(broad)
    # Tight contact shadow.
    contact = Image.new("L", star.size, 0)
    contact.paste(alpha, (6, 9))
    contact = contact.filter(ImageFilter.GaussianBlur(8))
    contact = contact.point(lambda v: int(v * 0.22))
    contact_layer = Image.new("RGBA", star.size, (0, 0, 0, 0))
    contact_layer.putalpha(contact)
    out = Image.new("RGBA", star.size, (0, 0, 0, 0))
    out = Image.alpha_composite(out, shadow)
    out = Image.alpha_composite(out, contact_layer)
    out = Image.alpha_composite(out, star)
    return out


def white_preview(star, size=380):
    canvas = Image.new("RGBA", (size, size), (255, 255, 255, 255))
    s = star.resize((size, size), Image.LANCZOS)
    return Image.alpha_composite(canvas, s)


def label_font():
    for path in (r"C:\Windows\Fonts\segoeui.ttf", r"C:\Windows\Fonts\arial.ttf"):
        if os.path.exists(path):
            return ImageFont.truetype(path, 20)
    return ImageFont.load_default()


def main():
    finals = {}
    for name in COLORS:
        star = with_shadow(os.path.join(RAW, f"star_{name}.png"))
        finals[name] = star
        star.save(os.path.join(FINAL, f"star_{name}.png"), optimize=True)
        # Production asset replacement.
        star.save(os.path.join(ASSETS, f"star_{name}.png"), optimize=True)

    # Real display-size checks.
    for size in (300, 380, 460):
        white_preview(finals["yellow"], size).save(
            os.path.join(CAND, f"yellow_{size}.png"))

    # Candidate comparison on white.
    font = label_font()
    canvas = Image.new("RGB", (1200, 480), "white")
    for i, (key, label) in enumerate((
            ("candidate_A_soft", "A  soft paper"),
            ("candidate_B_semi", "B  semi-realistic"),
            ("candidate_C_ui", "C  UI illustration"))):
        img = Image.open(os.path.join(HERE, "raw", key + ".png")).convert("RGBA")
        img = white_preview(with_shadow(os.path.join(HERE, "raw", key + ".png")), 360)
        canvas.paste(img.convert("RGB"), (i * 400 + 20, 40))
        ImageDraw.Draw(canvas).text((i * 400 + 20, 10), label, fill="black", font=font)
    canvas.save(os.path.join(CAND, "candidate_compare.png"))

    # Nine-color sheet.
    sheet = Image.new("RGB", (3 * 360, 3 * 360), "white")
    for i, name in enumerate(COLORS):
        thumb = white_preview(finals[name], 360)
        sheet.paste(thumb.convert("RGB"), ((i % 3) * 360, (i // 3) * 360))
    sheet.save(os.path.join(CAND, "final_colors.png"), optimize=True)
    print("COMPOSED", FINAL, ASSETS)


if __name__ == "__main__":
    main()

