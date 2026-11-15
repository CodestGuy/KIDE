"""Star-aware, line-led kaleidoscope skin generator v2 (art lab)."""
import colorsys
import hashlib
import math
import os
import random

from PIL import Image, ImageDraw, ImageFilter

HERE = os.path.dirname(os.path.abspath(__file__))
NEUTRAL = os.path.join(HERE, "neutral", "neutral_star.png")
OUT = os.path.join(HERE, "skin_v2")
os.makedirs(OUT, exist_ok=True)
S = 2048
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


def pal(hexc, family):
    r, g, b = [v / 255.0 for v in rgb(hexc)]
    h, l, s = colorsys.rgb_to_hls(r, g, b)
    def hls(hh, ll, ss):
        return tuple(max(0, min(255, int(v * 255))) for v in
                     colorsys.hls_to_rgb(hh % 1, max(0.03, min(0.97, ll)),
                                         max(0.03, min(1, ss))))
    main = rgb(hexc)
    light = hls(h, l + (0.10 if family == "damask" else 0.20), s * 0.85)
    pale = hls(h, l + 0.32, max(0.10, s * 0.35))
    dark = hls(h, l - 0.22, s)
    accent = (244, 204, 124) if family != "damask" else hls(h, l + 0.10, s * 0.30)
    return main, light, dark, pale, accent


def neutral():
    return Image.open(NEUTRAL).convert("RGBA").rotate(180, expand=False).resize((S, S), Image.LANCZOS)


def boundary(mask):
    px = mask.load()
    rho = []
    for i in range(1440):
        a = -math.pi + i * 2 * math.pi / 1440
        dx, dy = math.cos(a), math.sin(a)
        last = 1
        for r in range(1, int(C)):
            x, y = int(C + dx * r), int(C + dy * r)
            if not (0 <= x < S and 0 <= y < S):
                break
            if px[x, y] > 12:
                last = r
        rho.append(last)
    return rho


def at(rho, q, a):
    i = int(((a + math.pi) % (2 * math.pi)) / (2 * math.pi) * len(rho)) % len(rho)
    r = rho[i] * q
    return C + math.cos(a) * r, C + math.sin(a) * r


def line(draw, pts, color, width):
    draw.line(pts, fill=color, width=width, joint="curve")


def dashed_ring(draw, rho, q, color, width=2, segments=240, dash=9, gap=13):
    for i in range(segments):
        if (i // dash) % 2:
            continue
        a0 = -math.pi + i * 2 * math.pi / segments
        a1 = -math.pi + (i + 1) * 2 * math.pi / segments
        line(draw, [at(rho, q, a0), at(rho, q, a1)], color, width)


def leaf(draw, rho, q, a, length, width, color, outline=None, ow=2):
    cx, cy = at(rho, q, a)
    # Draw a pointed leaf in local radial/tangential coordinates.
    ca, sa = math.cos(a), math.sin(a)
    pts = []
    for k in range(13):
        t = k / 12
        x = -width * math.sin(t * math.pi)
        y = -length * math.cos(t * math.pi)
        pts.append((cx + x * ca - y * sa, cy + x * sa + y * ca))
    for k in range(13):
        t = k / 12
        x = width * math.sin(t * math.pi)
        y = length * math.cos(t * math.pi)
        pts.append((cx + x * ca - y * sa, cy + x * sa + y * ca))
    draw.polygon(pts, fill=color, outline=outline, width=ow)


def gem(draw, x, y, w, h, fill, outline, width=2):
    draw.polygon([(x, y - h), (x + w, y), (x, y + h), (x - w, y)],
                 fill=fill, outline=outline, width=width)


def generate(seed_text, difficulty, family):
    seed = int(hashlib.sha256(seed_text.encode()).hexdigest()[:16], 16)
    rnd = random.Random(seed)
    main, light, dark, pale, accent = pal(BASE[difficulty], family)
    nimg = neutral()
    rho = boundary(nimg.getchannel("A"))
    base = Image.new("RGBA", (S, S), (*main, 255))
    d = ImageDraw.Draw(base)
    # Subtle tonal field, no giant high-contrast blocks.
    for i in range(10):
        q = 0.98 - i * 0.085
        col = dark if i % 3 == 1 else main
        d.ellipse((C - C * q, C - C * q, C + C * q, C + C * q),
                  outline=(*col, 255), width=4)

    # Pattern is a transparent ink layer.  All of it is placed through the
    # star-aware q coordinate, so rings follow valleys and tips instead of
    # being circular arcs clipped by the silhouette.
    ink = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    p = ImageDraw.Draw(ink)
    # ---- Macro center medallion -------------------------------------------------
    center_kind = rnd.randrange(3)
    # Layered petals; only the innermost jewel is filled strongly.
    for layer in range(3):
        n = 10 + layer * 5
        for k in range(n):
            a = -math.pi / 2 + k * 2 * math.pi / n + layer * 0.04
            q = 0.035 + layer * 0.055
            leaf(p, rho, q, a, C * (0.055 + layer * 0.018),
                 C * (0.012 + layer * 0.006), None,
                 (*light, 235) if layer < 2 else (*accent, 220), 3)
    d.ellipse((C - C * 0.022, C - C * 0.022, C + C * 0.022, C + C * 0.022),
              fill=accent, outline=dark, width=4)
    d.ellipse((C - C * 0.009, C - C * 0.009, C + C * 0.009, C + C * 0.009),
              fill=dark)

    # ---- Main structural rings -------------------------------------------------
    ring_count = 9 + rnd.randrange(5)
    for r in range(2, ring_count):
        q = 0.035 + 0.92 * r / ring_count
        # Fine guide lines, kept inside the shape.
        dashed_ring(p, rho, q, (*light, 145), 2, 360, 5, 8)
        n = 20 if family != "mosaic" else 24
        off = rnd.random() * 0.2
        for k in range(n):
            a = -math.pi / 2 + (k + off) * 2 * math.pi / n
            qq = q + (0.01 if (k + r) % 2 else -0.01)
            sz = C * (0.009 + 0.004 * (r % 3))
            x, y = at(rho, qq, a)
            if family == "mosaic":
                gem(p, x, y, sz * 0.9, sz * 1.8, None, (*light, 230), 2)
                gem(p, x, y, sz * 0.4, sz * 0.9, (*accent, 200), None, 1)
            elif family == "brocade":
                leaf(p, rho, qq, a, sz * 2.2, sz * 0.8, None,
                     (*pale, 220), 2)
                p.arc((x - sz, y - sz * 1.4, x + sz, y + sz * 1.4),
                      200, 340, fill=(*accent, 180), width=2)
            elif family == "arabesque":
                p.arc((x - sz * 2, y - sz, x + sz * 2, y + sz),
                      190, 350, fill=(*light, 220), width=2)
                p.arc((x - sz, y - sz * 1.8, x + sz, y + sz * 1.8),
                      20, 170, fill=(*pale, 150), width=2)
            elif family == "damask":
                gem(p, x, y, sz, sz * 1.7, None, (*light, 120), 2)
            else:
                # Kaleidoscope shard.
                p.polygon([(x, y - sz), (x + sz, y + sz * .5),
                           (x - sz * .6, y + sz)],
                          outline=(*light, 220), width=2)
                gem(p, x, y, sz * .25, sz * .45, (*accent, 210), None, 1)
        # Sparse micro ring.
        for k in range(n * 2):
            a = -math.pi / 2 + k * 2 * math.pi / (n * 2)
            x, y = at(rho, q + 0.018, a)
            p.ellipse((x - 2, y - 2, x + 2, y + 2), fill=(*pale, 170))

    # ---- Dedicated star-tip ornaments -----------------------------------------
    for arm in range(5):
        a = -math.pi / 2 + arm * 2 * math.pi / 5
        for i, q in enumerate((0.70, 0.79, 0.87, 0.93)):
            x, y = at(rho, q, a)
            # Long tapering leaf owned by the tip, not a clipped ring.
            leaf(p, rho, q, a, C * (0.055 - i * 0.008),
                 C * 0.012, None,
                 ((pale if i % 2 else light) + (220,)), 3)
            if i == 1:
                gem(p, x, y, C * .018, C * .04, None, (*accent, 220), 2)
        # mirrors at +/- 0.10 rad
        for da in (-0.11, 0.11):
            for q in (0.76, 0.86):
                leaf(p, rho, q, a + da, C * .035, C * .007, None,
                     (*light, 150), 2)

    # ---- Star-contour-following border ----------------------------------------
    for q, col, width in ((0.955, (*pale, 170), 3),
                          (0.972, (*light, 220), 2),
                          (0.986, (*accent, 190), 2)):
        pts = [at(rho, q, -math.pi + i * 2 * math.pi / 720) for i in range(721)]
        line(p, pts, col, width)
    for k in range(80):
        a = -math.pi + k * 2 * math.pi / 80
        x, y = at(rho, .945, a)
        p.ellipse((x - 3, y - 3, x + 3, y + 3), fill=(*accent, 160))

    # ---- Micro lace and restrained grain --------------------------------------
    for i in range(30):
        q = .04 + i * .031
        pts = [at(rho, q, -math.pi + j * 2 * math.pi / 360) for j in range(361)]
        line(p, pts, (*dark, 80 if i % 2 else 110), 1)
    for k in range(100):
        a = rnd.random() * 2 * math.pi
        q = .22 + rnd.random() * .65
        x, y = at(rho, q, a)
        p.ellipse((x - 3, y - 3, x + 3, y + 3), fill=(*pale, 130))

    # Compose pattern over base, then clip to the neutral alpha.
    base = Image.alpha_composite(base, ink)
    mask = nimg.getchannel("A")
    base.putalpha(mask)
    # Lighting from a genuinely neutral Blender render; pattern ink only
    # modulates local albedo, never replaces volume shading.
    b = base.load()
    n = nimg.load()
    for y in range(S):
        for x in range(S):
            r, g, bl, a = b[x, y]
            if not a:
                continue
            nr, ng, nb, _ = n[x, y]
            lum = (0.2126 * nr + 0.7152 * ng + 0.0722 * nb) / 255.0
            # Keep the base color in shadow/midtones and retain a little of
            # the neutral highlight; avoid a flat multiply.
            shade = 0.58 + 0.47 * lum
            b[x, y] = (min(255, int(r * shade)), min(255, int(g * shade)),
                       min(255, int(bl * shade)), a)
    final = with_shadow(base.resize((1024, 1024), Image.LANCZOS))
    return final, {"family": family, "center": center_kind, "rings": ring_count}


def with_shadow(star):
    alpha = star.getchannel("A")
    shadow = Image.new("RGBA", star.size, (0, 0, 0, 0))
    broad = Image.new("L", star.size, 0)
    broad.paste(alpha, (18, 24))
    broad = broad.filter(ImageFilter.GaussianBlur(28)).point(lambda v: int(v * 0.17))
    shadow.putalpha(broad)
    out = Image.alpha_composite(Image.new("RGBA", star.size, (0, 0, 0, 0)), shadow)
    contact = Image.new("L", star.size, 0)
    contact.paste(alpha, (6, 9))
    contact = contact.filter(ImageFilter.GaussianBlur(8)).point(lambda v: int(v * 0.18))
    c = Image.new("RGBA", star.size, (0, 0, 0, 0))
    c.putalpha(contact)
    out = Image.alpha_composite(out, c)
    return Image.alpha_composite(out, star)


def main():
    for i, fam in enumerate(FAMILIES):
        img, meta = generate(f"KIDE_STAR_SKIN_V1|red|P{2000+i}|{fam}", "red", fam)
        img.save(os.path.join(OUT, f"red_{fam}.png"), optimize=True)
        print(meta)


if __name__ == "__main__":
    main()
