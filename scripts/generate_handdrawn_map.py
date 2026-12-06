r"""
Generates the 2048x2048 Hand-Drawn Topographical Valley Map (T_UI_ValleyMap_HandDrawn.png)
for Reclaimed Frontier (重生荒野), aligned 1:1 with ARiverValleyWorld::GetValleyHeightMeters
over the [-500m, +500m] world coordinate extent.

Output: D:\ReclaimedFrontier\.scratch\RawAssets\UI_And_VFX\T_UI_ValleyMap_HandDrawn.png
"""

import math
import os
import random
import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

OUT_DIR = r"D:\ReclaimedFrontier\.scratch\RawAssets\UI_And_VFX"
os.makedirs(OUT_DIR, exist_ok=True)
MAP_SIZE = 2048

SERIF_FONT = r"C:\Windows\Fonts\NotoSerifSC-VF.ttf"
SANS_FONT = r"C:\Windows\Fonts\NotoSansSC-VF.ttf"


def get_font(path, size):
    try:
        return ImageFont.truetype(path, size)
    except Exception:
        return ImageFont.load_default()


def eval_valley_height_grid(size=MAP_SIZE):
    """Exact numpy mirror of ARiverValleyWorld::GetValleyHeightMeters(Xm, Ym)."""
    # Pixel (px, py) -> World Xm, Ym in [-500, +500].
    # Note: In Unreal world coords +X is East (right), +Y is South (down on top-down map) or let's match
    # CartographyComponent tile mapping: X in [-500..+500] left->right, Y in [-500..+500] top->bottom
    # (north top = Y=-500 or Y=+500? Let's match exact HUD PlayerNormX/Y!).
    # Wait: In ARiverValleyWorld & Cartography:
    # Let's check: Cryo-Vault is (0, -200m), Watchtower is (-160m, -60m), Bridge is (0, +30m), North Homestead is (24m, +180m)!
    #Wait: In UE5, Cryo-Vault (0, -200m) is SOUTH (-Y), North Homestead (24m, +180m) is NORTH (+Y)!
    # So on a standard North-Up cartographic map:
    #   Top of map (py = 0)  -> Ym = +500m (North)
    #   Bottom of map (py = size-1) -> Ym = -500m (South)
    #   Left of map (px = 0) -> Xm = -500m (West)
    #   Right of map (px = size-1) -> Xm = +500m (East)
    xs = np.linspace(-500.0, 500.0, size, dtype=np.float32)
    ys = np.linspace(500.0, -500.0, size, dtype=np.float32)
    xm, ym = np.meshgrid(xs, ys)

    creek_center_y = 12.0 * np.sin(xm * 0.015)
    dist_to_creek = np.abs(ym - creek_center_y)
    creek_carve = -4.6 * np.exp(-(dist_to_creek * dist_to_creek) / (16.0 * 16.0))

    base = 1.2 + 0.008 * np.clip(ym + 120.0, 0.0, 450.0)
    base += 1.6 * np.sin(xm * 0.018) * np.cos(ym * 0.017)
    base += 2.2 * np.power(np.abs(xm) / 500.0, 1.8) * 8.0

    basin_dist_m = np.sqrt(xm * xm + (ym + 10.0) * (ym + 10.0))
    rim_alpha = np.clip((basin_dist_m - 230.0) / 180.0, 0.0, 1.0)
    creek_corridor_mask = np.clip((dist_to_creek - 22.0) / 28.0, 0.25, 1.0)
    rim_noise = 0.78 + 0.22 * np.sin(xm * 0.025) * np.cos(ym * 0.023)
    canyon_rim = 46.0 * (rim_alpha * rim_alpha) * rim_noise * creek_corridor_mask

    wdx = xm - (-160.0)
    wdy = ym - (-60.0)
    watchtower_ridge = 23.0 * np.exp(-(wdx * wdx + wdy * wdy) / (62.0 * 62.0))

    height = base + canyon_rim + creek_carve + watchtower_ridge

    cdx = xm
    cdy = ym - (-200.0)
    camp_alpha = np.exp(-(cdx * cdx + cdy * cdy) / (26.0 * 26.0))
    height = height * (1.0 - camp_alpha) + 2.0 * camp_alpha

    ndx = xm - 12.0
    ndy = ym - 180.0
    north_alpha = np.exp(-(ndx * ndx + ndy * ndy) / (28.0 * 28.0))
    height = height * (1.0 - north_alpha) + 3.6 * north_alpha

    return xm, ym, dist_to_creek, height


def world_to_px(xm, ym, size=MAP_SIZE):
    px = (xm + 500.0) / 1000.0 * (size - 1)
    py = (500.0 - ym) / 1000.0 * (size - 1)
    return float(px), float(py)


def draw_sketchy_pine_tree(draw, cx, cy, scale=1.0, ink=(62, 54, 42, 165)):
    # Hand-sketched cartographic conifer icon
    h = 18.0 * scale
    w = 9.0 * scale
    # Trunk
    draw.line([(cx, cy + h * 0.2), (cx, cy - h * 0.65)], fill=ink, width=max(1, int(1.6 * scale)))
    # 3 zig-zag sketchy bough tiers
    for tier, (ty, tw) in enumerate([(0.65, 0.35), (0.35, 0.65), (0.05, 0.95)]):
        y_top = cy - h * (ty + 0.25)
        y_bot = cy - h * (ty - 0.05)
        dx = w * tw
        draw.line([(cx, y_top), (cx - dx, y_bot)], fill=ink, width=max(1, int(1.4 * scale)))
        draw.line([(cx, y_top), (cx + dx, y_bot)], fill=ink, width=max(1, int(1.4 * scale)))
    draw.line([(cx - w * 0.45, cy + h * 0.22), (cx + w * 0.45, cy + h * 0.22)], fill=ink, width=1)


def draw_compass_rose(draw, cx, cy, radius, font_label):
    ink = (54, 41, 28, 225)
    faint_ink = (96, 74, 52, 175)
    gold_fill = (182, 140, 74, 210)
    dark_fill = (62, 46, 30, 220)

    # Outer double ring & degree ticks
    draw.ellipse([cx - radius, cy - radius, cx + radius, cy + radius], outline=ink, width=3)
    r_in = radius * 0.86
    draw.ellipse([cx - r_in, cy - r_in, cx + r_in, cy + r_in], outline=faint_ink, width=2)
    for deg in range(0, 360, 15):
        a = math.radians(deg)
        r0 = radius * (0.86 if deg % 45 == 0 else 0.91)
        draw.line([
            (cx + math.cos(a) * r0, cy + math.sin(a) * r0),
            (cx + math.cos(a) * radius, cy + math.sin(a) * radius),
        ], fill=ink, width=2 if deg % 45 == 0 else 1)

    # 8-point shaded compass star (N points up = -Y on image)
    for idx, ang_deg in enumerate([0, 90, 180, 270, 45, 135, 225, 315]):
        is_card = idx < 4
        tip_r = radius * (0.82 if is_card else 0.56)
        side_r = radius * (0.17 if is_card else 0.11)
        a = math.radians(ang_deg - 90)
        tip = (cx + math.cos(a) * tip_r, cy + math.sin(a) * tip_r)
        left = (cx + math.cos(a - math.pi * 0.25) * side_r, cy + math.sin(a - math.pi * 0.25) * side_r)
        right = (cx + math.cos(a + math.pi * 0.25) * side_r, cy + math.sin(a + math.pi * 0.25) * side_r)
        draw.polygon([(cx, cy), left, tip], fill=dark_fill if idx == 0 else (gold_fill if is_card else faint_ink))
        draw.polygon([(cx, cy), tip, right], fill=(225, 208, 174, 215))
        draw.line([left, tip, right], fill=ink, width=2)

    draw.text((cx, cy - radius - 22), "北 N", font=font_label, fill=(132, 34, 26, 240), anchor="mm")
    draw.text((cx, cy + radius + 20), "南 S", font=font_label, fill=ink, anchor="mm")
    draw.text((cx + radius + 24, cy), "东 E", font=font_label, fill=ink, anchor="mm")
    draw.text((cx - radius - 24, cy), "西 W", font=font_label, fill=ink, anchor="mm")


def draw_landmark_sketch_and_label(draw, xm, ym, title, sub, icon_type, font_title, font_sub):
    px, py = world_to_px(xm, ym)
    ink = (42, 30, 20, 235)
    crimson = (146, 46, 36, 230)

    if icon_type == "vault":
        # Bunkered hillside portal sketch + crimson highlight ring
        draw.arc([px - 26, py - 22, px + 26, py + 22], start=180, end=360, fill=ink, width=4)
        draw.rectangle([px - 22, py - 4, px + 22, py + 14], outline=ink, width=3, fill=(210, 194, 162, 180))
        draw.line([(px, py - 4), (px, py + 14)], fill=ink, width=2)
        draw.ellipse([px - 32, py - 32, px + 32, py + 32], outline=crimson, width=2)
    elif icon_type == "tower":
        # Firewatch lookout tower sketch
        draw.polygon([(px, py - 32), (px - 18, py - 14), (px + 18, py - 14)], outline=ink, fill=(185, 134, 72, 190))
        draw.rectangle([px - 12, py - 14, px + 12, py - 2], outline=ink, width=2, fill=(224, 202, 168, 210))
        draw.line([(px - 10, py - 2), (px - 16, py + 24)], fill=ink, width=3)
        draw.line([(px + 10, py - 2), (px + 16, py + 24)], fill=ink, width=3)
        draw.line([(px - 12, py + 10), (px + 14, py + 22)], fill=ink, width=2)
        draw.line([(px + 12, py + 10), (px - 14, py + 22)], fill=ink, width=2)
    elif icon_type == "bridge":
        # Collapsed deck span across creek
        draw.line([(px - 28, py - 8), (px - 6, py - 8)], fill=ink, width=5)
        draw.line([(px + 7, py - 5), (px + 28, py - 8)], fill=ink, width=5)
        draw.line([(px - 22, py - 8), (px - 22, py + 16)], fill=ink, width=3)
        draw.line([(px + 22, py - 8), (px + 22, py + 16)], fill=ink, width=3)
    elif icon_type == "cabin":
        # Homestead gabled cabin + anvil mark
        draw.polygon([(px, py - 24), (px - 22, py - 6), (px + 22, py - 6)], outline=ink, fill=(166, 108, 66, 200))
        draw.rectangle([px - 17, py - 6, px + 17, py + 16], outline=ink, width=3, fill=(224, 205, 174, 210))
        draw.rectangle([px - 5, py + 2, px + 5, py + 16], fill=ink)

    # Cream halo behind text for razor-sharp readability over contours
    for dx in (-2, 0, 2):
        for dy in (-2, 0, 2):
            if dx != 0 or dy != 0:
                draw.text((px + dx, py + 34 + dy), title, font=font_title, fill=(238, 224, 194, 210), anchor="mt")
                draw.text((px + dx, py + 62 + dy), sub, font=font_sub, fill=(238, 224, 194, 195), anchor="mt")
    draw.text((px, py + 34), title, font=font_title, fill=ink, anchor="mt")
    draw.text((px, py + 62), sub, font=font_sub, fill=(92, 68, 46, 220), anchor="mt")


def generate_map():
    print("Evaluating exact 2048x2048 valley terrain grid...")
    xm, ym, dist_to_creek, h = eval_valley_height_grid(MAP_SIZE)

    # Subtle hillshade (NW light source) + watercolor elevation washes
    gy, gx = np.gradient(h)
    slope_shade = np.clip(0.5 + (-gx * 0.45 + gy * 0.45) * 0.55, 0.0, 1.0)

    # Aged parchment base texture with multi-octave organic paper grain
    rng = np.random.default_rng(2026)
    coarse = Image.fromarray((rng.uniform(0, 255, (128, 128))).astype(np.uint8)).resize((MAP_SIZE, MAP_SIZE), Image.Resampling.BICUBIC)
    fine = Image.fromarray((rng.uniform(0, 255, (512, 512))).astype(np.uint8)).resize((MAP_SIZE, MAP_SIZE), Image.Resampling.BILINEAR)
    grain = (np.asarray(coarse, dtype=np.float32) * 0.65 + np.asarray(fine, dtype=np.float32) * 0.35) / 255.0 - 0.5

    # Parchment warm palette: valley floor sage-ochre -> midland warm tan -> canyon ridge umber
    h_norm = np.clip((h - (-2.0)) / 42.0, 0.0, 1.0)
    r = 228.0 - h_norm * 36.0 + (slope_shade - 0.5) * 26.0 + grain * 18.0
    g = 214.0 - h_norm * 42.0 + (slope_shade - 0.5) * 22.0 + grain * 16.0
    b = 178.0 - h_norm * 44.0 + (slope_shade - 0.5) * 18.0 + grain * 14.0

    # Faint mossy green watercolor wash across low valley terraces
    meadow_mask = np.clip(1.0 - np.abs(h - 3.0) / 8.0, 0.0, 1.0) * np.clip((dist_to_creek - 14.0) / 26.0, 0.0, 1.0)
    r -= meadow_mask * 16.0
    g += meadow_mask * 4.0
    b -= meadow_mask * 14.0

    # Blue-slate watercolor creek bed & bank wash
    water_core = np.clip(1.0 - dist_to_creek / 10.5, 0.0, 1.0)
    water_wash = np.clip(1.0 - dist_to_creek / 22.0, 0.0, 1.0) * 0.42
    creek_mix = np.maximum(water_core * 0.88, water_wash)
    r = r * (1.0 - creek_mix) + 96.0 * creek_mix
    g = g * (1.0 - creek_mix) + 136.0 * creek_mix
    b = b * (1.0 - creek_mix) + 150.0 * creek_mix

    # Crisp Anti-aliased Topographical Contour Lines (Minor every 3.5m, Major index every 14m)
    minor_step = 3.5
    major_step = 14.0
    minor_phase = np.abs(np.mod(h + minor_step * 0.5, minor_step) - minor_step * 0.5)
    major_phase = np.abs(np.mod(h + major_step * 0.5, major_step) - major_step * 0.5)
    grad_mag = np.sqrt(gx * gx + gy * gy) + 1e-4
    minor_line = np.clip(1.0 - (minor_phase / (grad_mag * 1.15)), 0.0, 1.0)
    major_line = np.clip(1.0 - (major_phase / (grad_mag * 1.85)), 0.0, 1.0)

    # Suppress contours right inside creek water surface for legibility
    dry_mask = np.clip((dist_to_creek - 8.0) / 6.0, 0.0, 1.0)
    minor_line *= dry_mask * 0.34
    major_line *= dry_mask * 0.68

    r = r * (1.0 - minor_line) + 92.0 * minor_line
    g = g * (1.0 - minor_line) + 74.0 * minor_line
    b = b * (1.0 - minor_line) + 52.0 * minor_line

    r = r * (1.0 - major_line) + 64.0 * major_line
    g = g * (1.0 - major_line) + 48.0 * major_line
    b = b * (1.0 - major_line) + 33.0 * major_line

    # Aged border vignette darkening
    u = np.linspace(-1.0, 1.0, MAP_SIZE, dtype=np.float32)
    vx, vy = np.meshgrid(u, u)
    edge_dist = np.maximum(np.abs(vx), np.abs(vy))
    vignette = np.clip((edge_dist - 0.80) / 0.22, 0.0, 1.0)
    r = r * (1.0 - vignette * 0.38) + 74.0 * (vignette * 0.38)
    g = g * (1.0 - vignette * 0.38) + 55.0 * (vignette * 0.38)
    b = b * (1.0 - vignette * 0.38) + 36.0 * (vignette * 0.38)

    rgb = np.stack([np.clip(r, 0, 255), np.clip(g, 0, 255), np.clip(b, 0, 255)], axis=-1).astype(np.uint8)
    img = Image.fromarray(rgb, mode="RGB").convert("RGBA")
    draw = ImageDraw.Draw(img, "RGBA")

    # Hand-inked bank outlines along winding creek + gentle water ripples
    left_bank = []
    right_bank = []
    center_ripples = []
    for sx in range(-490, 495, 6):
        cy_m = 12.0 * math.sin(sx * 0.015)
        left_bank.append(world_to_px(sx, cy_m + 9.5))
        right_bank.append(world_to_px(sx, cy_m - 9.5))
        center_ripples.append(world_to_px(sx, cy_m))
    draw.line(left_bank, fill=(56, 72, 74, 210), width=3)
    draw.line(right_bank, fill=(56, 72, 74, 210), width=3)
    for idx in range(0, len(center_ripples) - 4, 5):
        draw.line([center_ripples[idx], center_ripples[idx + 2]], fill=(224, 236, 238, 140), width=2)

    # Hand-inked dotted trail connecting Cryo-Vault -> Bridge -> North Homestead & Watchtower Spur
    def draw_dashed_trail(pts_m):
        px_pts = [world_to_px(x, y) for x, y in pts_m]
        for i in range(len(px_pts) - 1):
            x0, y0 = px_pts[i]
            x1, y1 = px_pts[i + 1]
            dist = math.hypot(x1 - x0, y1 - y0)
            steps = max(2, int(dist / 16.0))
            for s in range(0, steps, 2):
                f0 = s / float(steps)
                f1 = min(1.0, (s + 0.9) / float(steps))
                draw.line([
                    (x0 + (x1 - x0) * f0, y0 + (y1 - y0) * f0),
                    (x0 + (x1 - x0) * f1, y0 + (y1 - y0) * f1),
                ], fill=(108, 66, 38, 175), width=3)

    draw_dashed_trail([(0, -200), (-36, -135), (-18, -55), (0, 30), (14, 105), (24, 180)])
    draw_dashed_trail([(-18, -55), (-92, -62), (-160, -60)])

    # Scatter hand-sketched pine clusters on forested slopes (avoiding creek & landmark plazas)
    py_rng = random.Random(42)
    landmarks_m = [(0, -200), (-160, -60), (0, 30), (24, 180)]
    for _ in range(360):
        tx = py_rng.uniform(-450, 450)
        ty = py_rng.uniform(-450, 450)
        creek_d = abs(ty - 12.0 * math.sin(tx * 0.015))
        if creek_d < 22.0:
            continue
        if any(math.hypot(tx - lx, ty - ly) < 42.0 for lx, ly in landmarks_m):
            continue
        px, py = world_to_px(tx, ty)
        draw_sketchy_pine_tree(draw, px, py, scale=py_rng.uniform(0.75, 1.25))

    # Faint surveyor cartographic grid lines (every 200m) + coordinate ticks
    font_grid = get_font(SANS_FONT, 19)
    for gm in (-400, -200, 0, 200, 400):
        gx_px, _ = world_to_px(gm, 0)
        _, gy_px = world_to_px(0, gm)
        draw.line([(gx_px, 52), (gx_px, MAP_SIZE - 52)], fill=(96, 76, 52, 58), width=1)
        draw.line([(52, gy_px), (MAP_SIZE - 52, gy_px)], fill=(96, 76, 52, 58), width=1)
        draw.text((gx_px, 56), f"{gm:+d}m", font=font_grid, fill=(74, 54, 34, 210), anchor="mt")

    # Ornate Hand-Drawn Double Frame Border
    draw.rectangle([28, 28, MAP_SIZE - 28, MAP_SIZE - 28], outline=(58, 43, 28, 220), width=5)
    draw.rectangle([42, 42, MAP_SIZE - 42, MAP_SIZE - 42], outline=(94, 72, 48, 195), width=2)

    # Landmark Sketches & Chinese Topographical Annotations
    font_title = get_font(SERIF_FONT, 26)
    font_sub = get_font(SANS_FONT, 18)
    draw_landmark_sketch_and_label(draw, 0, -200, "14号休眠舱", "Cryo-Vault · 海拔 2m", "vault", font_title, font_sub)
    draw_landmark_sketch_and_label(draw, -160, -60, "西岭瞭望塔", "高岭视野 · 海拔 25m", "tower", font_title, font_sub)
    draw_landmark_sketch_and_label(draw, 0, 30, "坍塌公路桥", "断桥涉水点", "bridge", font_title, font_sub)
    draw_landmark_sketch_and_label(draw, 24, 180, "北岸锻造营", "工坊遗址 · 农田", "cabin", font_title, font_sub)

    # Creek Name Flowing Along Water
    font_creek = get_font(SERIF_FONT, 25)
    cx_m, cy_m = world_to_px(210, 12.0 * math.sin(210 * 0.015) - 24)
    draw.text((cx_m, cy_m), "雾 杉 冰 河", font=font_creek, fill=(44, 72, 82, 220), anchor="mm")

    # Top-Left Cartographic Title Cartouche
    cart_box = [68, 68, 608, 178]
    draw.rectangle(cart_box, fill=(236, 222, 192, 220), outline=(66, 48, 32, 225), width=3)
    draw.rectangle([76, 76, 600, 170], outline=(112, 86, 56, 170), width=1)
    draw.text((338, 108), "雾 杉 河 谷 勘 测 图", font=get_font(SERIF_FONT, 34), fill=(44, 31, 20, 245), anchor="mm")
    draw.text((338, 148), "RECLAIMED FRONTIER · 1:5000 等高线手绘卷", font=get_font(SANS_FONT, 18), fill=(92, 68, 44, 225), anchor="mm")

    # Bottom-Right Compass Rose & Scale Bar (100m = 204.8 px)
    draw_compass_rose(draw, MAP_SIZE - 175, MAP_SIZE - 175, 92, get_font(SERIF_FONT, 22))
    sb_x0 = 84
    sb_y = MAP_SIZE - 102
    px_per_100m = int(100.0 / 1000.0 * MAP_SIZE)
    draw.rectangle([sb_x0 - 16, sb_y - 34, sb_x0 + px_per_100m * 2 + 24, sb_y + 28], fill=(236, 222, 192, 205), outline=(74, 54, 36, 190), width=2)
    draw.rectangle([sb_x0, sb_y, sb_x0 + px_per_100m, sb_y + 10], fill=(56, 42, 28, 230))
    draw.rectangle([sb_x0 + px_per_100m, sb_y, sb_x0 + px_per_100m * 2, sb_y + 10], outline=(56, 42, 28, 230), width=2)
    f_sb = get_font(SANS_FONT, 18)
    draw.text((sb_x0, sb_y - 14), "0", font=f_sb, fill=(56, 42, 28, 230), anchor="mm")
    draw.text((sb_x0 + px_per_100m, sb_y - 14), "100m", font=f_sb, fill=(56, 42, 28, 230), anchor="mm")
    draw.text((sb_x0 + px_per_100m * 2, sb_y - 14), "200m", font=f_sb, fill=(56, 42, 28, 230), anchor="mm")

    out_path = os.path.join(OUT_DIR, "T_UI_ValleyMap_HandDrawn.png")
    img.save(out_path)
    print(f"[SAVED] {out_path} ({img.size})")
    return out_path


if __name__ == "__main__":
    generate_map()
