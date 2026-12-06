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
    w, h = 1024 * SS // 2, 48 * SS // 2
    img = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    arr = np.zeros((h, w, 4), dtype=np.float32)
    x = np.linspace(-1, 1, w)[None, :]
    y = np.linspace(-1, 1, h)[:, None]
    fade = (1 - smoothstep(0.35, 1.0, np.abs(x)))
    vert = 1 - smoothstep(0.2, 1.0, np.abs(y))
    arr[..., :3] = CHAR
    arr[..., 3] = fade * vert * 0.55 * 255
    img = Image.fromarray(arr.astype(np.uint8), "RGBA")
    d = ImageDraw.Draw(img)
    # thin bone hairlines top and bottom, fading at the edges
    line = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    ld = ImageDraw.Draw(line)
    ld.line([(0, 2 * SS), (w, 2 * SS)], fill=BONE + (110,), width=SS // 2 + 1)
    ld.line([(0, h - 2 * SS), (w, h - 2 * SS)], fill=BONE + (60,), width=SS // 2 + 1)
    la = np.array(line).astype(np.float32)
    la[..., 3] *= np.broadcast_to(fade, la.shape[:2])
    img = Image.alpha_composite(img, Image.fromarray(la.astype(np.uint8), "RGBA"))
    d = ImageDraw.Draw(img)
    # centre notch
    cx = w // 2
    d.polygon([(cx - 6 * SS, 0), (cx + 6 * SS, 0), (cx, 7 * SS)], fill=AMBER + (255,))
    save(img.resize((1024, 48), Image.LANCZOS), "T_UI_CompassBar")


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
    w, h = 512, 128
    x = np.linspace(0, 1, w)[None, :]
    y = np.linspace(-1, 1, h)[:, None]
    a = (1 - smoothstep(0.05, 1.0, x)) ** 1.3 * (1 - smoothstep(0.55, 1.0, np.abs(y)) * 0.6) * 0.78
    save(rgba_from(CHAR, np.broadcast_to(a, (h, w)).copy()), "T_UI_PanelGradient")
    # centred variant for toasts / prompts
    xc = np.linspace(-1, 1, w)[None, :]
    a2 = (1 - smoothstep(0.25, 1.0, np.abs(xc))) * (1 - smoothstep(0.35, 1.0, np.abs(y))) * 0.75
    save(rgba_from(CHAR, a2), "T_UI_PromptGradient")


def divider():
    w, h = 512, 8
    x = np.linspace(-1, 1, w)[None, :]
    y = np.linspace(-1, 1, h)[:, None]
    a = (1 - smoothstep(0.2, 1.0, np.abs(x))) * (1 - smoothstep(0.0, 0.6, np.abs(y)))
    save(rgba_from((255, 255, 255), a), "T_UI_Divider")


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
    fire_flame()
    water_normal()
    dust_mote()
