"""Generate the custom UI + VFX textures for the Reclaimed Frontier HUD overhaul.

Art direction: "field journal at dusk" - deep charcoal glass, bone-white type,
a single warm amber accent, aged parchment for the map.  Everything is drawn
procedurally (PIL + numpy) at 4x and downsampled for clean anti-aliasing.

Output: D:\\ReclaimedFrontier\\.scratch\\RawAssets\\UI_And_VFX\\*.png
"""
import math
import os

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

OUT = r"D:\ReclaimedFrontier\.scratch\RawAssets\UI_And_VFX"
os.makedirs(OUT, exist_ok=True)
RNG = np.random.default_rng(1337)
SS = 4  # supersampling factor

BONE = (236, 228, 210)
AMBER = (232, 170, 84)
CHAR = (14, 16, 15)


def save(img, name):
    path = os.path.join(OUT, name + ".png")
    img.save(path)
    print("wrote", path, img.size)


def periodic_noise(n, falloff=2.0, seed=0):
    """Tileable fractal noise via FFT filtering, normalized 0..1."""
    rng = np.random.default_rng(seed)
    white = rng.standard_normal((n, n))
    f = np.fft.fft2(white)
    fx = np.fft.fftfreq(n)[:, None]
    fy = np.fft.fftfreq(n)[None, :]
    r = np.sqrt(fx * fx + fy * fy)
    r[0, 0] = 1.0
    f *= 1.0 / (r ** falloff)
    f[0, 0] = 0
    out = np.real(np.fft.ifft2(f))
    out -= out.min()
    out /= max(out.max(), 1e-9)
    return out


def smoothstep(e0, e1, x):
    t = np.clip((x - e0) / (e1 - e0), 0.0, 1.0)
    return t * t * (3 - 2 * t)


def rgba_from(rgb, alpha):
    h, w = alpha.shape
    arr = np.zeros((h, w, 4), dtype=np.uint8)
    arr[..., 0] = rgb[0]
    arr[..., 1] = rgb[1]
    arr[..., 2] = rgb[2]
    arr[..., 3] = np.clip(alpha * 255.0, 0, 255).astype(np.uint8)
    return Image.fromarray(arr, "RGBA")


# --------------------------------------------------------------------------
# Screen-space overlays
# --------------------------------------------------------------------------
def menu_vignette():
    w, h = 1920, 1080
    x = np.linspace(0, 1, w)[None, :]
    y = np.linspace(0, 1, h)[:, None]
    left = (1 - smoothstep(0.0, 0.62, x)) ** 1.6 * 0.92
    bottom = smoothstep(0.55, 1.0, y) ** 1.5 * 0.75
    top = (1 - smoothstep(0.0, 0.18, y)) * 0.45
    cx, cy = x - 0.5, (y - 0.5) * (h / w)
    radial = smoothstep(0.35, 0.85, np.sqrt(cx * cx + cy * cy) * 1.4) * 0.55
    a = np.clip(left + bottom + top + radial - left * bottom * 0.5, 0, 0.96)
    grain = periodic_noise(1024, 0.6, 3)
    grain = np.tile(grain, (2, 2))[:h, :w]
    a = np.clip(a + (grain - 0.5) * 0.03, 0, 1)
    save(rgba_from((6, 8, 7), a), "T_UI_MenuVignette")


def edge_vignette():
    n = 1024
    x = np.linspace(-1, 1, n)[None, :]
    y = np.linspace(-1, 1, n)[:, None]
    d = np.sqrt((x * 0.92) ** 2 + (y * 1.0) ** 2)
    noise = periodic_noise(n, 1.4, 7)
    d = d + (noise - 0.5) * 0.18
    a = smoothstep(0.62, 1.32, d) ** 1.25
    save(rgba_from((255, 255, 255), a), "T_UI_EdgeVignette")


def compass_bar():
    w, h = 1024 * 2, 56 * 2
    arr = np.zeros((h, w, 4), dtype=np.float32)
    x = np.linspace(-1, 1, w)[None, :]
    y = np.linspace(-1, 1, h)[:, None]
    fade = (1 - smoothstep(0.58, 1.0, np.abs(x)))
    vert = 1 - smoothstep(0.32, 1.0, np.abs(y))
    arr[..., :3] = (10, 13, 12)
    arr[..., 3] = fade * vert * 0.88 * 255
    img = Image.fromarray(arr.astype(np.uint8), "RGBA")
    # Graduated brass/bone degree tick marks & crisp hairlines
    line = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    ld = ImageDraw.Draw(line)
    ld.line([(0, 6), (w, 6)], fill=BONE + (175,), width=2)
    ld.line([(0, h - 6), (w, h - 6)], fill=BONE + (105,), width=2)
    for tx in range(32, w - 32, 24):
        is_major = ((tx - w // 2) % 96 == 0)
        tick_h = 16 if is_major else 9
        col = AMBER + (235,) if is_major else BONE + (170,)
        ld.line([(tx, 6), (tx, 6 + tick_h)], fill=col, width=3 if is_major else 2)
    la = np.array(line).astype(np.float32)
    la[..., 3] *= np.broadcast_to(fade, la.shape[:2])
    img = Image.alpha_composite(img, Image.fromarray(la.astype(np.uint8), "RGBA"))
    d = ImageDraw.Draw(img)
    cx = w // 2
    d.polygon([(cx - 10, 0), (cx + 10, 0), (cx, 13)], fill=AMBER + (255,))
    save(img.resize((1024, 56), Image.LANCZOS), "T_UI_CompassBar")


def rounded_pill(w, h, fill, radius=None):
    img = Image.new("RGBA", (w * SS, h * SS), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    r = (radius if radius is not None else h // 2) * SS
    d.rounded_rectangle([0, 0, w * SS - 1, h * SS - 1], radius=r, fill=fill)
    return img


def bars():
    w, h = 256, 16
    track = rounded_pill(w, h, (255, 255, 255, 255))
    ta = np.array(track).astype(np.float32)
    ta[..., :3] = (20, 22, 21)
    ta[..., 3] *= 0.55
    save(Image.fromarray(ta.astype(np.uint8), "RGBA").resize((w, h), Image.LANCZOS), "T_UI_BarTrack")

    fill = rounded_pill(w, h, (255, 255, 255, 255))
    fa = np.array(fill).astype(np.float32)
    yy = np.linspace(0, 1, fa.shape[0])[:, None]
    shade = 1.0 - 0.28 * yy + 0.12 * (1 - smoothstep(0.0, 0.3, yy))
    for c in range(3):
        fa[..., c] = np.clip(255 * shade, 0, 255)
    save(Image.fromarray(fa.astype(np.uint8), "RGBA").resize((w, h), Image.LANCZOS), "T_UI_BarFill")


def slot(selected):
    n = 128
    s = n * SS
    img = Image.new("RGBA", (s, s), (0, 0, 0, 0))
    # glass body with vertical gradient
    body = np.zeros((s, s, 4), dtype=np.float32)
    yy = np.linspace(0, 1, s)[:, None]
    body[..., 0] = 18 + 10 * (1 - yy)
    body[..., 1] = 21 + 10 * (1 - yy)
    body[..., 2] = 20 + 8 * (1 - yy)
    body[..., 3] = 255 * (0.62 if not selected else 0.74)
    mask = Image.new("L", (s, s), 0)
    ImageDraw.Draw(mask).rounded_rectangle([2 * SS, 2 * SS, s - 2 * SS, s - 2 * SS], radius=14 * SS, fill=255)
    m = np.array(mask).astype(np.float32) / 255
    body[..., 3] *= m
    img = Image.fromarray(np.clip(body, 0, 255).astype(np.uint8), "RGBA")
    d = ImageDraw.Draw(img)
    col = AMBER + (255,) if selected else BONE + (70,)
    d.rounded_rectangle([2 * SS, 2 * SS, s - 2 * SS, s - 2 * SS], radius=14 * SS, outline=col,
                        width=(3 if selected else 2) * SS // 2 + 1)
    # inner top highlight
    d.line([(18 * SS, 6 * SS), (s - 18 * SS, 6 * SS)], fill=(255, 255, 255, 38), width=SS)
    if selected:
        glow = Image.new("RGBA", (s, s), (0, 0, 0, 0))
        ImageDraw.Draw(glow).rounded_rectangle([4 * SS, 4 * SS, s - 4 * SS, s - 4 * SS], radius=14 * SS,
                                               outline=AMBER + (150,), width=6 * SS)
        glow = glow.filter(ImageFilter.GaussianBlur(6 * SS))
        img = Image.alpha_composite(glow, img)
        # little bottom pip
        ImageDraw.Draw(img).rounded_rectangle([s // 2 - 14 * SS, s - 9 * SS, s // 2 + 14 * SS, s - 6 * SS],
                                              radius=2 * SS, fill=AMBER + (255,))
    save(img.resize((n, n), Image.LANCZOS), "T_UI_SlotSelected" if selected else "T_UI_SlotFrame")


def panel_gradient():
    # High-contrast dark frosted slate tactical backing (non-transparent edge readability)
    w, h = 512, 256
    s = (w * 2, h * 2)
    img = Image.new("RGBA", s, (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    d.rounded_rectangle([4, 4, s[0] - 5, s[1] - 5], radius=18, fill=(12, 16, 15, 226), outline=(146, 132, 102, 170), width=3)
    # Thin warm bronze left accent bar on HUD cards
    d.rectangle([6, 20, 14, s[1] - 20], fill=AMBER + (240,))
    save(img.resize((w, h), Image.LANCZOS), "T_UI_PanelGradient")

    # Dark crisp pill for centered prompts/toasts
    img2 = Image.new("RGBA", s, (0, 0, 0, 0))
    d2 = ImageDraw.Draw(img2)
    d2.rounded_rectangle([6, 6, s[0] - 7, s[1] - 7], radius=16, fill=(12, 16, 15, 232), outline=AMBER + (185,), width=3)
    save(img2.resize((w, h), Image.LANCZOS), "T_UI_PromptGradient")


def tactical_card():
    # Frosted dark tactical card frame for inventory, inspector, recipe cards, and map shell
    w, h = 512, 512
    img = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    d.rounded_rectangle([3, 3, w - 4, h - 4], radius=10, fill=(13, 17, 16, 238), outline=(130, 126, 114, 155), width=2)
    d.line([(16, 4), (w - 16, 4)], fill=(255, 255, 255, 45), width=1)
    save(img, "T_UI_TacticalCard")

    # Top-right permanent live radar/minimap bezel (square tactical compass ring)
    m = 512
    mf = Image.new("RGBA", (m, m), (0, 0, 0, 0))
    dm = ImageDraw.Draw(mf)
    dm.rounded_rectangle([4, 4, m - 5, m - 5], radius=14, outline=(196, 154, 88, 225), width=4)
    dm.rounded_rectangle([10, 10, m - 11, m - 11], radius=10, outline=(28, 34, 31, 210), width=4)
    save(mf, "T_UI_MinimapFrame")


def water_foam():
    # Seamless tileable organic whitewater creek foam mask
    n = 512
    f1 = periodic_noise(n, 2.2, 41)
    f2 = periodic_noise(n, 1.3, 42)
    cells = np.clip((f1 * 0.65 + f2 * 0.45 - 0.50) * 3.4, 0.0, 1.0)
    arr = np.dstack([np.full((n, n), 238.0), np.full((n, n), 246.0), np.full((n, n), 248.0), cells * 255.0]).astype(np.uint8)
    save(Image.fromarray(arr, "RGBA"), "T_WaterFoam")


def divider():
    w, h = 1024, 16
    x = np.linspace(-1, 1, w)[None, :]
    y = np.linspace(-1, 1, h)[:, None]
    a = (1 - smoothstep(0.15, 1.0, np.abs(x))) * (1 - smoothstep(0.0, 0.35, np.abs(y)))
    diamond = np.clip(1.0 - (np.abs(x) * 42.0 + np.abs(y) * 1.4), 0.0, 1.0)
    a = np.clip(a + diamond, 0.0, 1.0)
    save(rgba_from(BONE, a), "T_UI_Divider")


def parchment():
    n = 1024
    base = periodic_noise(n, 1.8, 11)
    fine = periodic_noise(n, 0.9, 12)
    fibres = periodic_noise(n, 1.2, 13)
    col = np.zeros((n, n, 3), dtype=np.float32)
    paper = np.array([214, 196, 158], dtype=np.float32)
    dark = np.array([150, 120, 82], dtype=np.float32)
    t = np.clip(base * 0.75 + fine * 0.25, 0, 1)
    col[:] = paper * (1 - t[..., None] * 0.45) + dark * (t[..., None] * 0.45)
    col *= (0.94 + fibres[..., None] * 0.1)
    # stains
    stains = smoothstep(0.62, 0.8, periodic_noise(n, 2.2, 14))
    col *= (1 - stains[..., None] * 0.22)
    # burnt, irregular edges
    x = np.linspace(-1, 1, n)[None, :]
    y = np.linspace(-1, 1, n)[:, None]
    edge = np.maximum(np.abs(x), np.abs(y)) + (periodic_noise(n, 1.5, 15) - 0.5) * 0.12
    burn = smoothstep(0.80, 0.95, edge)
    col *= (1 - burn[..., None] * 0.75)
    alpha = 1 - smoothstep(0.95, 0.985, edge)
    arr = np.dstack([np.clip(col, 0, 255), alpha * 255]).astype(np.uint8)
    save(Image.fromarray(arr, "RGBA"), "T_UI_ParchmentMap")


def reticle():
    n = 64
    s = n * SS
    img = Image.new("RGBA", (s, s), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    c = s // 2
    d.ellipse([c - 5 * SS, c - 5 * SS, c + 5 * SS, c + 5 * SS], fill=(0, 0, 0, 90))
    d.ellipse([c - 3 * SS, c - 3 * SS, c + 3 * SS, c + 3 * SS], fill=(255, 255, 255, 235))
    save(img.resize((n, n), Image.LANCZOS), "T_UI_Reticle")
    # interaction ring
    img = Image.new("RGBA", (s, s), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    d.ellipse([c - 22 * SS, c - 22 * SS, c + 22 * SS, c + 22 * SS], outline=(255, 255, 255, 220), width=2 * SS)
    d.ellipse([c - 3 * SS, c - 3 * SS, c + 3 * SS, c + 3 * SS], fill=(255, 255, 255, 255))
    save(img.resize((n, n), Image.LANCZOS), "T_UI_ReticleInteract")


# --------------------------------------------------------------------------
# Icons (white glyphs, tinted in Slate)
# --------------------------------------------------------------------------
def icon_canvas():
    s = 128 * SS
    return Image.new("RGBA", (s, s), (0, 0, 0, 0)), s


def finish_icon(img, name):
    # soft dark drop shadow for readability over bright skies
    a = img.split()[3]
    shadow = Image.new("RGBA", img.size, (0, 0, 0, 0))
    shadow.putalpha(a.filter(ImageFilter.GaussianBlur(5 * SS)).point(lambda v: int(v * 0.55)))
    out = Image.alpha_composite(shadow, img)
    save(out.resize((128, 128), Image.LANCZOS), name)


W = (255, 255, 255, 255)


def icon_health():
    img, s = icon_canvas()
    d = ImageDraw.Draw(img)
    u = s / 128
    # heart from two circles + triangle
    d.ellipse([22 * u, 26 * u, 66 * u, 70 * u], fill=W)
    d.ellipse([62 * u, 26 * u, 106 * u, 70 * u], fill=W)
    d.polygon([(24 * u, 56 * u), (104 * u, 56 * u), (64 * u, 104 * u)], fill=W)
    finish_icon(img, "T_UI_Icon_Health")


def icon_stamina():
    img, s = icon_canvas()
    d = ImageDraw.Draw(img)
    u = s / 128
    d.polygon([(72 * u, 14 * u), (32 * u, 72 * u), (60 * u, 72 * u), (52 * u, 114 * u),
               (96 * u, 52 * u), (68 * u, 52 * u)], fill=W)
    finish_icon(img, "T_UI_Icon_Stamina")


def icon_hunger():
    img, s = icon_canvas()
    d = ImageDraw.Draw(img)
    u = s / 128
    # fork + knife: universally legible "food" glyph
    for fx in (30, 42, 54):
        d.rounded_rectangle([fx * u, 14 * u, (fx + 6) * u, 50 * u], radius=3 * u, fill=W)
    d.rounded_rectangle([30 * u, 44 * u, 60 * u, 62 * u], radius=9 * u, fill=W)
    d.rounded_rectangle([39 * u, 56 * u, 51 * u, 114 * u], radius=6 * u, fill=W)
    d.pieslice([70 * u, 12 * u, 106 * u, 96 * u], 270, 90, fill=W)
    d.rectangle([84 * u, 12 * u, 88 * u, 70 * u], fill=W)
    d.rounded_rectangle([80 * u, 60 * u, 94 * u, 114 * u], radius=7 * u, fill=W)
    finish_icon(img, "T_UI_Icon_Hunger")


def icon_thirst():
    img, s = icon_canvas()
    d = ImageDraw.Draw(img)
    u = s / 128
    d.ellipse([30 * u, 50 * u, 98 * u, 116 * u], fill=W)
    d.polygon([(64 * u, 10 * u), (32 * u, 76 * u), (96 * u, 76 * u)], fill=W)
    d.arc([42 * u, 62 * u, 86 * u, 104 * u], 110, 170, fill=(0, 0, 0, 0), width=int(6 * u))
    finish_icon(img, "T_UI_Icon_Thirst")


def icon_temp():
    img, s = icon_canvas()
    d = ImageDraw.Draw(img)
    u = s / 128
    d.rounded_rectangle([54 * u, 12 * u, 74 * u, 84 * u], radius=10 * u, outline=W, width=int(7 * u))
    d.ellipse([42 * u, 74 * u, 86 * u, 118 * u], fill=W)
    d.rectangle([60 * u, 44 * u, 68 * u, 84 * u], fill=W)
    for yy in (28, 42, 56):
        d.line([(80 * u, yy * u), (92 * u, yy * u)], fill=W, width=int(5 * u))
    finish_icon(img, "T_UI_Icon_Temp")


def icon_bag():
    img, s = icon_canvas()
    d = ImageDraw.Draw(img)
    u = s / 128
    d.rounded_rectangle([46 * u, 14 * u, 82 * u, 40 * u], radius=12 * u, outline=W, width=int(7 * u))
    d.rounded_rectangle([24 * u, 30 * u, 104 * u, 114 * u], radius=18 * u, fill=W)
    d.rounded_rectangle([40 * u, 66 * u, 88 * u, 98 * u], radius=6 * u, fill=(0, 0, 0, 0))
    d.rounded_rectangle([44 * u, 70 * u, 84 * u, 94 * u], radius=4 * u, fill=W)
    d.line([(40 * u, 80 * u), (88 * u, 80 * u)], fill=(0, 0, 0, 0), width=int(4 * u))
    finish_icon(img, "T_UI_Icon_Bag")


def icon_compass_marker():
    img, s = icon_canvas()
    d = ImageDraw.Draw(img)
    u = s / 128
    d.polygon([(64 * u, 10 * u), (100 * u, 112 * u), (64 * u, 88 * u), (28 * u, 112 * u)], fill=W)
    finish_icon(img, "T_UI_Icon_Player")


def core_ring_back():
    n = 256
    s = n * 2
    x = np.linspace(-1, 1, s)[None, :]
    y = np.linspace(-1, 1, s)[:, None]
    r = np.sqrt(x * x + y * y)
    # Dark smoked charcoal medallion + warm bronze hairline rim (RDR2 core style)
    fill_a = (1.0 - smoothstep(0.84, 0.88, r)) * 0.80
    rim = (1.0 - smoothstep(0.0, 0.035, np.abs(r - 0.87))) * 0.55
    arr = np.zeros((s, s, 4), dtype=np.uint8)
    col = np.array([14, 16, 15], dtype=np.float32) * (1.0 - rim[..., None]) + np.array([156, 128, 86], dtype=np.float32) * rim[..., None]
    arr[..., :3] = np.clip(col, 0, 255).astype(np.uint8)
    arr[..., 3] = np.clip(np.maximum(fill_a, rim) * 255.0, 0, 255).astype(np.uint8)
    save(Image.fromarray(arr, "RGBA").resize((n, n), Image.LANCZOS), "T_UI_CoreBack")


def icon_map_pin():
    img, s = icon_canvas()
    d = ImageDraw.Draw(img)
    u = s / 128
    # Hand-inked field survey pin marker
    d.ellipse([34 * u, 16 * u, 94 * u, 76 * u], fill=W)
    d.polygon([(38 * u, 58 * u), (90 * u, 58 * u), (64 * u, 114 * u)], fill=W)
    d.ellipse([48 * u, 30 * u, 80 * u, 62 * u], fill=(0, 0, 0, 0))
    finish_icon(img, "T_UI_Icon_MapPin")


def finish_item_icon(img, name):
    # Subtle soft drop shadow beneath illustrated icon + downsample to crisp 256x256
    out = Image.new("RGBA", img.size, (0, 0, 0, 0))
    alpha = img.split()[3]
    sh = Image.new("RGBA", img.size, (0, 0, 0, 140))
    sh.putalpha(alpha.filter(ImageFilter.GaussianBlur(10)))
    out.alpha_composite(sh, (0, 10))
    out.alpha_composite(img)
    save(out.resize((256, 256), Image.LANCZOS), name)


def item_cooked_meat():
    s = 512
    img = Image.new("RGBA", (s, s), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    # Bone shaft protruding right
    d.line([(295, 295), (420, 395)], fill=(236, 224, 198, 255), width=36)
    d.ellipse([400, 368, 444, 412], fill=(236, 224, 198, 255))
    d.ellipse([386, 392, 430, 436], fill=(224, 210, 182, 255))
    # Roasted haunch body with rich glaze & char grill marks
    d.ellipse([86, 128, 368, 368], fill=(166, 72, 42, 255), outline=(64, 26, 14, 255), width=8)
    d.ellipse([112, 148, 326, 320], fill=(198, 96, 54, 255))
    d.ellipse([142, 168, 232, 230], fill=(232, 148, 92, 220))
    for k in range(3):
        off = k * 46
        d.arc([136 + off, 142, 220 + off, 340], start=230, end=315, fill=(52, 22, 12, 200), width=10)
    finish_item_icon(img, "T_UI_Item_CookedMeat")


def item_berry():
    s = 512
    img = Image.new("RGBA", (s, s), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    # Twigs & serrated leaves
    d.line([(245, 92), (245, 190)], fill=(92, 66, 38, 255), width=12)
    d.polygon([(245, 130), (146, 98), (118, 152), (218, 178)], fill=(78, 124, 62, 255), outline=(38, 66, 30, 255))
    d.polygon([(248, 126), (346, 94), (376, 150), (274, 174)], fill=(92, 142, 74, 255), outline=(38, 66, 30, 255))
    # Cluster of 3 plump forest berries with specular dew highlights
    for bx, by, r, base, hi in [
        (195, 290, 82, (152, 34, 58, 255), (222, 92, 114, 230)),
        (314, 296, 78, (132, 26, 52, 255), (208, 76, 100, 230)),
        (254, 224, 84, (176, 40, 64, 255), (238, 118, 132, 240)),
    ]:
        d.ellipse([bx - r, by - r, bx + r, by + r], fill=base, outline=(56, 14, 24, 255), width=6)
        d.ellipse([bx - r * 0.45, by - r * 0.55, bx - r * 0.05, by - r * 0.15], fill=hi)
    finish_item_icon(img, "T_UI_Item_Berry")


def item_water():
    s = 512
    img = Image.new("RGBA", (s, s), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    # Brass & leather wilderness canteen flask
    d.rectangle([222, 66, 290, 116], fill=(116, 86, 54, 255), outline=(42, 30, 18, 255), width=6)
    d.rectangle([210, 108, 302, 136], fill=(176, 142, 86, 255), outline=(52, 40, 24, 255), width=6)
    d.ellipse([116, 136, 396, 430], fill=(74, 118, 144, 255), outline=(34, 56, 72, 255), width=8)
    d.arc([118, 138, 394, 428], start=15, end=165, fill=(138, 102, 64, 255), width=20)
    # Embossed water drop crest
    d.polygon([(256, 200), (208, 294), (304, 294)], fill=(196, 232, 248, 235))
    d.ellipse([204, 260, 308, 356], fill=(196, 232, 248, 235))
    finish_item_icon(img, "T_UI_Item_Water")


def item_bandage():
    s = 512
    img = Image.new("RGBA", (s, s), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    # Rolled unbleached field gauze bandage + tail + red medical cross tag
    d.polygon([(250, 310), (416, 376), (392, 422), (206, 352)], fill=(214, 204, 182, 255), outline=(72, 64, 52, 255))
    d.ellipse([112, 110, 344, 344], fill=(236, 228, 210, 255), outline=(72, 64, 52, 255), width=8)
    d.ellipse([172, 170, 284, 284], outline=(176, 164, 142, 230), width=8)
    d.ellipse([212, 210, 244, 244], fill=(122, 110, 92, 220))
    # Crimson medic cross
    d.rectangle([282, 140, 312, 230], fill=(186, 44, 42, 255))
    d.rectangle([252, 170, 342, 200], fill=(186, 44, 42, 255))
    finish_item_icon(img, "T_UI_Item_Bandage")


def item_splint():
    s = 512
    img = Image.new("RGBA", (s, s), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    # Twin carved wooden field splints lashed with hemp cloth wraps
    d.rounded_rectangle([126, 78, 204, 434], radius=16, fill=(172, 126, 78, 255), outline=(58, 38, 20, 255), width=7)
    d.rounded_rectangle([296, 78, 374, 434], radius=16, fill=(158, 112, 68, 255), outline=(58, 38, 20, 255), width=7)
    for ry in (152, 256, 358):
        d.rounded_rectangle([104, ry - 26, 396, ry + 26], radius=14, fill=(224, 210, 182, 255), outline=(72, 60, 44, 255), width=6)
        d.line([(120, ry - 6), (380, ry + 8)], fill=(152, 134, 108, 200), width=5)
    finish_item_icon(img, "T_UI_Item_Splint")


def item_stew():
    s = 512
    img = Image.new("RGBA", (s, s), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    # Cast-iron campfire pot filled with rich venison & root stew + wooden ladle
    d.line([(310, 206), (416, 102)], fill=(172, 122, 74, 255), width=22)
    d.ellipse([90, 206, 422, 412], fill=(54, 52, 54, 255), outline=(22, 22, 24, 255), width=8)
    d.ellipse([104, 166, 408, 276], fill=(74, 72, 74, 255), outline=(26, 26, 28, 255), width=8)
    # Savory amber-brown broth surface + chunky meat/carrots/herbs
    d.ellipse([126, 184, 386, 258], fill=(178, 94, 42, 255))
    for cx, cy, r, col in [
        (195, 222, 18, (124, 52, 26, 255)),
        (278, 226, 16, (124, 52, 26, 255)),
        (242, 204, 14, (226, 124, 44, 255)),
        (320, 212, 13, (226, 124, 44, 255)),
        (225, 236, 11, (92, 146, 68, 255)),
        (294, 200, 10, (92, 146, 68, 255)),
    ]:
        d.ellipse([cx - r, cy - r, cx + r, cy + r], fill=col)
    finish_item_icon(img, "T_UI_Item_Stew")


# --------------------------------------------------------------------------
# VFX
# --------------------------------------------------------------------------
def fire_flame():
    w, h = 256, 512
    x = np.linspace(-1, 1, w)[None, :]
    y = np.linspace(0, 1, h)[:, None][::-1]  # 0 at bottom, 1 at top
    noise = periodic_noise(512, 1.3, 21)[:h, :w]
    noise2 = periodic_noise(512, 0.8, 22)[:h, :w]
    xd = x + (noise - 0.5) * 0.45 * y
    yn = np.clip(y, 0, 1)
    width = 0.92 * np.power(yn, 0.5) * np.power(1 - yn, 1.2) / 0.358
    width = np.maximum(width, 1e-3)
    r = np.abs(xd) / width
    core = 1 - smoothstep(0.0, 1.0, r)
    core *= 1 - smoothstep(0.75, 1.0, y)
    core *= smoothstep(0.0, 0.08, y)
    core = np.clip(core * (0.8 + noise2 * 0.4), 0, 1)
    # colour ramp: deep red -> orange -> yellow -> near white
    ramp_pos = np.array([0.0, 0.25, 0.55, 0.8, 1.0])
    ramp_col = np.array([[90, 10, 0], [200, 50, 6], [255, 130, 20], [255, 205, 90], [255, 248, 220]], dtype=np.float32)
    rgb = np.zeros((h, w, 3), dtype=np.float32)
    for c in range(3):
        rgb[..., c] = np.interp(core, ramp_pos, ramp_col[:, c])
    alpha = smoothstep(0.02, 0.45, core)
    # 4-edge fade so no hard quad borders ever show
    ex = 1 - smoothstep(0.82, 1.0, np.abs(x))
    ey = smoothstep(0.0, 0.04, y) * (1 - smoothstep(0.9, 1.0, y))
    alpha *= ex * ey
    arr = np.dstack([rgb, alpha * 255]).astype(np.uint8)
    save(Image.fromarray(arr, "RGBA"), "T_FireFlame_RGBA")


def water_normal():
    n = 1024
    hgt = np.zeros((n, n), dtype=np.float64)
    u = np.linspace(0, 2 * math.pi, n, endpoint=False)
    X, Y = np.meshgrid(u, u)
    # gentle long swells (integer frequencies keep it tileable)
    for fx, fy, amp, ph in [(1, 3, 0.35, 0.3), (4, -1, 0.25, 1.1), (-3, 5, 0.12, 2.0), (7, 2, 0.06, 0.7)]:
        hgt += amp * np.sin(fx * X + fy * Y + ph)
    hgt += periodic_noise(n, 2.6, 31) * 2.2
    hgt += periodic_noise(n, 1.8, 32) * 0.35
    strength = 1.1
    dx = (np.roll(hgt, -1, axis=1) - np.roll(hgt, 1, axis=1)) * n / (2 * math.pi) / 40.0 * strength
    dy = (np.roll(hgt, -1, axis=0) - np.roll(hgt, 1, axis=0)) * n / (2 * math.pi) / 40.0 * strength
    nz = np.ones_like(dx)
    length = np.sqrt(dx * dx + dy * dy + nz * nz)
    nx, ny, nz = -dx / length, -dy / length, nz / length
    rgb = np.dstack([(nx * 0.5 + 0.5), (ny * 0.5 + 0.5), (nz * 0.5 + 0.5)]) * 255
    save(Image.fromarray(np.clip(rgb, 0, 255).astype(np.uint8), "RGB"), "T_WaterRipple_Normal")


def dust_mote():
    n = 64
    x = np.linspace(-1, 1, n)[None, :]
    y = np.linspace(-1, 1, n)[:, None]
    r = np.sqrt(x * x + y * y)
    a = (1 - smoothstep(0.0, 1.0, r)) ** 2
    save(rgba_from((255, 244, 220), a), "T_DustMote")


def weathered_concrete_diffuse():
    """Seamless 1024x1024 neutral grey weathered concrete with subtle formwork seams and faint moss patina."""
    n = 1024
    macro = periodic_noise(n, 2.0, 71)
    med = periodic_noise(n, 1.4, 72)
    fine = periodic_noise(n, 0.7, 73)
    # Vertical rain-streak weathering
    streak_1d = periodic_noise(n, 1.5, 74)[0, :][None, :]
    streak_2d = np.repeat(streak_1d, n, axis=0) * (0.5 + 0.5 * periodic_noise(n, 2.4, 75))

    base = 0.48 + (macro - 0.5) * 0.16 + (med - 0.5) * 0.10 + (fine - 0.5) * 0.08 - streak_2d * 0.07
    # Subtle poured-concrete panel seams (every 256 px)
    gy, gx = np.mgrid[0:n, 0:n]
    seam_x = np.minimum(gx % 256, 256 - (gx % 256))
    seam_y = np.minimum(gy % 256, 256 - (gy % 256))
    seam = np.exp(-np.minimum(seam_x, seam_y).astype(np.float32) * 0.8)
    base -= seam * 0.09

    # Neutral cool concrete RGB + subtle 6% olive dampness in low cavities
    moss_mask = smoothstep(0.55, 0.85, macro * 0.6 + streak_2d * 0.4) * 0.22
    r = np.clip(base * (1.0 - moss_mask * 0.14), 0.08, 0.88) * 255.0
    g = np.clip(base * (1.0 + moss_mask * 0.05), 0.08, 0.90) * 255.0
    b = np.clip(base * (1.0 - moss_mask * 0.16) * 0.98, 0.08, 0.88) * 255.0
    rgb = np.dstack([r, g, b]).astype(np.uint8)
    save(Image.fromarray(rgb, "RGB"), "T_WeatheredConcrete_D")


if __name__ == "__main__":
    menu_vignette()
    edge_vignette()
    compass_bar()
    bars()
    slot(False)
    slot(True)
    panel_gradient()
    divider()
    parchment()
    reticle()
    icon_health()
    icon_stamina()
    icon_hunger()
    icon_thirst()
    icon_temp()
    icon_bag()
    icon_compass_marker()
    core_ring_back()
    icon_map_pin()
    tactical_card()
    water_foam()
    # Note: T_UI_Item_* photorealistic 3A icons are produced by process_aaa_ui_assets.py & render_blender_resource_icons.py
    fire_flame()
    water_normal()
    dust_mote()
    weathered_concrete_diffuse()
