"""Vector-ornament kaleidoscope skin generator (art lab, deterministic)."""
import colorsys
import hashlib
import math
import os
import random

from PIL import Image, ImageDraw, ImageFilter

HERE = os.path.dirname(os.path.abspath(__file__))
NEUTRAL = os.path.join(HERE, "neutral", "neutral_star.png")
OUT = os.path.join(HERE, "skin_vectors")
os.makedirs(OUT, exist_ok=True)
S = 1536
C = S / 2.0
BASE = {
    "gray": "#8C8C8C", "red": "#E74C3C", "orange": "#F39C12",
    "yellow": "#F1C40F", "green": "#2ECC71", "teal": "#1ABC9C",
    "blue": "#3498DB", "purple": "#9B59B6", "black": "#2C3E50",
}
FAMILIES = ["kaleidoscope", "brocade", "mosaic", "arabesque", "damask"]


def rgb(h):
    h = h.lstrip("#")
    return tuple(int(h[i:i + 2], 16) for i in (0, 2, 4))


def palette(hexc, family):
    r, g, b = [v / 255.0 for v in rgb(hexc)]
    h, l, s = colorsys.rgb_to_hls(r, g, b)
    def hls(hh, ll, ss):
        return tuple(int(v * 255) for v in colorsys.hls_to_rgb(hh % 1, max(0, min(1, ll)), max(0, min(1, ss))))
    main = rgb(hexc)
    light = hls(h, l + (0.12 if family == "damask" else 0.24), s * 0.9)
    pale = hls(h, l + 0.36, max(0.08, s * 0.35))
    dark = hls(h, l - 0.22, s)
    accent = (244, 205, 126) if family != "damask" else hls(h, l + 0.1, s * 0.35)
    return main, light, dark, pale, accent


def neutral_alpha():
    im = Image.open(NEUTRAL).convert("RGBA").rotate(180, expand=False).resize((S, S), Image.LANCZOS)
    return im


def boundary(mask):
    bins = 720
    rho = [0] * bins
    px = mask.load()
    # Sample rays for the star silhouette.
    for bi in range(bins):
        a = -math.pi + (bi + 0.5) * 2 * math.pi / bins
        dx, dy = math.cos(a), math.sin(a)
        last = 0
        for r in range(1, int(C) + 1):
            x = int(C + dx * r)
            y = int(C + dy * r)
            if 0 <= x < S and 0 <= y < S and px[x, y] > 16:
                last = r
        rho[bi] = last
    return rho


def pstar(rho, q, theta):
    bi = int(((theta + math.pi) % (2 * math.pi)) / (2 * math.pi) * len(rho)) % len(rho)
    r = rho[bi] * q
    return C + math.cos(theta) * r, C + math.sin(theta) * r


def diamond(draw, cx, cy, w, h, fill=None, outline=None, width=2):
    pts = [(cx, cy - h), (cx + w, cy), (cx, cy + h), (cx - w, cy)]
    draw.polygon(pts, fill=fill, outline=outline, width=width)


def petal(draw, cx, cy, w, h, ang, fill=None, outline=None, width=2):
    # Pointed lens built from two quadratic-ish polygons.
    pts = []
    for i in range(9):
        t = i / 8
        pts.append((-w * math.sin(t * math.pi), -h * math.cos(t * math.pi)))
    for i in range(9):
        t = i / 8
        pts.append((w * math.sin(t * math.pi), h * math.cos(t * math.pi)))
    ca, sa = math.cos(ang), math.sin(ang)
    pp = [(cx + x * ca - y * sa, cy + x * sa + y * ca) for x, y in pts]
    draw.polygon(pp, fill=fill, outline=outline, width=width)


def ring_band(draw, rho, q0, q1, col, outline):
    pts = []
    for i in range(180):
        a = -math.pi + i * 2 * math.pi / 179
        pts.append(pstar(rho, q1, a))
    for i in range(179, -1, -1):
        a = -math.pi + i * 2 * math.pi / 179
        pts.append(pstar(rho, q0, a))
    draw.polygon(pts, fill=col, outline=outline, width=3)


def generate(seed, difficulty, family):
    rnd = random.Random(int(hashlib.sha256(seed.encode()).hexdigest()[:16], 16))
    main, light, dark, pale, accent = palette(BASE[difficulty], family)
    base = Image.new("RGB", (S, S), main)
    d = ImageDraw.Draw(base)
    neutral = neutral_alpha()
    rho = boundary(neutral.getchannel("A"))
    # Broad inner field, then many rings.  Fill is deliberately quiet; the
    # ornament is carried by dense fine linework.
    d.ellipse((C - C * 0.62, C - C * 0.62, C + C * 0.62, C + C * 0.62), fill=dark)
    d.ellipse((C - C * 0.52, C - C * 0.52, C + C * 0.52, C + C * 0.52), fill=main)
    bands = 5 + rnd.randrange(4)
    for i in range(1, bands + 1):
        q = i / (bands + 0.2)
        col = (main, light, dark)[i % 3]
        ring_band(d, rho, max(0, q - 0.012), min(1, q + 0.012), col, pale)

    # A soft golden center medallion.
    for k in range(12):
        a = -math.pi / 2 + k * math.pi / 6
        x, y = pstar(rho, 0.10, a)
        petal(d, x, y, 16 + rnd.randrange(8), 42 + rnd.randrange(14), a,
              light if k % 2 else pale, dark, 2)
    for k in range(10):
        a = -math.pi / 2 + k * math.pi / 5
        x, y = pstar(rho, 0.20, a)
        diamond(d, x, y, 22, 44, pale, dark, 2)
    d.ellipse((C - 42, C - 42, C + 42, C + 42), fill=accent, outline=dark, width=3)
    d.ellipse((C - 22, C - 22, C + 22, C + 22), fill=dark)

    # The five arm designs are explicit, not leftovers of circular rings.
    for arm in range(5):
        aa = -math.pi / 2 + arm * 2 * math.pi / 5
        for q in (0.42, 0.56, 0.70, 0.82):
            x, y = pstar(rho, q, aa)
            petal(d, x, y, 20, 60, aa, light if int(q * 10) % 2 else main, pale, 2)
            x2, y2 = pstar(rho, q, aa + 0.13)
            petal(d, x2, y2, 8, 26, aa, pale, dark, 1)
            x3, y3 = pstar(rho, q, aa - 0.13)
            petal(d, x3, y3, 8, 26, aa, pale, dark, 1)

    # Dense motif rings: 18 or 24 per ring, all rotated copies of five-fold
    # base designs.
    rings = 10 if family != "damask" else 8
    for r in range(2, rings + 1):
        q = 0.20 + 0.075 * r
        n = 24 if family != "mosaic" else 30
        for k in range(n):
            a = -math.pi / 2 + k * 2 * math.pi / n + rnd.random() * 0.008
            x, y = pstar(rho, q, a)
            if family == "mosaic":
                diamond(d, x, y, 12, 22, (light if (k + r) % 3 else accent), pale, 1)
            elif family == "brocade":
                petal(d, x, y, 10, 24, a, (pale if k % 4 else light), dark, 1)
            elif family == "arabesque":
                d.arc((x - 16, y - 26, x + 16, y + 26), 0, 360, fill=pale, width=2)
                diamond(d, x, y, 5, 10, accent)
            elif family == "damask":
                diamond(d, x, y, 8, 16, light if k % 3 == 0 else main, None)
            else:
                diamond(d, x, y, 9, 18, (light if k % 4 == 0 else main), pale, 1)
            # Micro inlay.
            if k % 2 == 0:
                d.ellipse((x - 2, y - 2, x + 2, y + 2), fill=pale)

    # Hairline rays to the star tips.
    for arm in range(5):
        aa = -math.pi / 2 + arm * 2 * math.pi / 5
        for da in (-0.10, 0.0, 0.10):
            pts = [pstar(rho, q / 80, aa + da * (q / 80)) for q in range(4, 76)]
            d.line(pts, fill=pale if da else accent, width=2 if da else 1)

    # Tiny star-point filigree.
    for arm in range(5):
        aa = -math.pi / 2 + arm * 2 * math.pi / 5
        for q in (0.86, 0.91, 0.96):
            x, y = pstar(rho, q, aa)
            d.ellipse((x - 4, y - 4, x + 4, y + 4), fill=accent)
        x, y = pstar(rho, 0.78, aa)
        diamond(d, x, y, 14, 34, pale, dark, 2)

    # High-frequency lace: thin concentric rings, dots and fabric grain.
    for i in range(28):
        q = 0.04 + i * 0.034
        pts = [pstar(rho, q, -math.pi + j * 2 * math.pi / 240) for j in range(241)]
        d.line(pts, fill=dark if i % 3 else pale, width=1)
    for i in range(80):
        a = rnd.random() * 2 * math.pi
        q = 0.3 + rnd.random() * 0.65
        x, y = pstar(rho, q, a)
        d.ellipse((x - 2, y - 2, x + 2, y + 2), fill=pale)

    # Clip pattern to star alpha and composite the neutral volume light.
    mask = neutral.getchannel("A")
    pattern = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    pattern.paste(base, (0, 0), mask)
    pa = pattern.load()
    na = neutral.load()
    for y in range(S):
        for x in range(S):
            r, g, b, a = pa[x, y]
            if a == 0:
                continue
            nr, ng, nb, _ = na[x, y]
            shade = 0.50 + ((0.2126 * nr + 0.7152 * ng + 0.0722 * nb) / 255.0) * 0.62
            pa[x, y] = (min(255, int(r * shade)), min(255, int(g * shade)),
                        min(255, int(b * shade)), a)
    return with_shadow(pattern), {"family": family}


def with_shadow(star):
    alpha = star.getchannel("A")
    shadow = Image.new("RGBA", star.size, (0, 0, 0, 0))
    broad = Image.new("L", star.size, 0)
    broad.paste(alpha, (18, 24))
    broad = broad.filter(ImageFilter.GaussianBlur(28)).point(lambda v: int(v * 0.18))
    shadow.putalpha(broad)
    out = Image.alpha_composite(Image.new("RGBA", star.size, (0, 0, 0, 0)), shadow)
    out = Image.alpha_composite(out, star)
    return out


def main():
    for i, fam in enumerate(FAMILIES):
        img, meta = generate(f"KIDE_STAR_SKIN_V1|red|P{1000 + i}|{fam}", "red", fam)
        img.save(os.path.join(OUT, f"red_{fam}.png"), optimize=True)
        print(meta)


if __name__ == "__main__":
    main()
