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
    ink = (28, 30, 26, 240)
    paper = (228, 224, 206, 245)
    amber = (205, 146, 62, 245)
    teal = (86, 178, 198, 245)

    # Crisp dark tactical medallion behind icon
    r_badge = 24
    draw.ellipse([px - r_badge, py - r_badge, px + r_badge, py + r_badge], fill=(22, 26, 23, 225), outline=amber if icon_type != "bridge" else teal, width=2)

    if icon_type == "vault":
        draw.rectangle([px - 12, py - 9, px + 12, py + 11], outline=paper, width=2, fill=(58, 66, 60, 220))
        draw.arc([px - 10, py - 14, px + 10, py + 2], start=180, end=360, fill=amber, width=2)
        draw.line([(px, py - 6), (px, py + 11)], fill=amber, width=2)
    elif icon_type == "tower":
        draw.polygon([(px, py - 14), (px - 10, py - 5), (px + 10, py - 5)], fill=amber)
        draw.line([(px - 7, py - 5), (px - 10, py + 13)], fill=paper, width=2)
        draw.line([(px + 7, py - 5), (px + 10, py + 13)], fill=paper, width=2)
        draw.line([(px - 8, py + 4), (px + 9, py + 11)], fill=paper, width=1)
        draw.line([(px + 8, py + 4), (px - 9, py + 11)], fill=paper, width=1)
    elif icon_type == "bridge":
        draw.line([(px - 15, py - 4), (px - 3, py - 4)], fill=paper, width=4)
        draw.line([(px + 4, py - 2), (px + 15, py - 4)], fill=paper, width=4)
        draw.line([(px - 11, py - 4), (px - 11, py + 10)], fill=amber, width=2)
        draw.line([(px + 11, py - 4), (px + 11, py + 10)], fill=amber, width=2)
    elif icon_type == "cabin":
        draw.polygon([(px, py - 14), (px - 13, py - 2), (px + 13, py - 2)], fill=amber)
        draw.rectangle([px - 10, py - 2, px + 10, py + 11], fill=(186, 174, 150, 235), outline=ink, width=1)
        draw.rectangle([px - 3, py + 3, px + 3, py + 11], fill=ink)

    # Dark drop shadow pill for razor-sharp label legibility over relief
    tw = max(len(title) * 20, len(sub) * 11, 110)
    pill_top = py + 29
    draw.rounded_rectangle([px - tw // 2 - 12, pill_top - 4, px + tw // 2 + 12, pill_top + 46], radius=6, fill=(14, 17, 15, 198), outline=(142, 124, 92, 140), width=1)
    draw.text((px, pill_top + 2), title, font=font_title, fill=(238, 232, 214, 250), anchor="mt")
    draw.text((px, pill_top + 26), sub, font=font_sub, fill=(176, 168, 146, 235), anchor="mt")


def fractal_noise(size, octaves):
    """Multi-octave seamless-feel numpy terrain grain."""
    rng = np.random.default_rng(202612)
    acc = np.zeros((size, size), dtype=np.float32)
    weight_sum = 0.0
    for res, w in octaves:
        grid = rng.uniform(0.0, 1.0, (res, res)).astype(np.float32)
        up = Image.fromarray((grid * 255.0).astype(np.uint8)).resize((size, size), Image.Resampling.BICUBIC)
        acc += (np.asarray(up, dtype=np.float32) / 255.0 - 0.5) * w
        weight_sum += w
    return acc / max(1e-5, weight_sum)


def generate_map():
    print("Evaluating exact 2048x2048 valley terrain grid (Swiss relief + tactical hypsometry)...")
    xm, ym, dist_to_creek, h = eval_valley_height_grid(MAP_SIZE)

    # Multi-azimuthal Swiss hillshade: primary NW 315° sun + soft NE 45° fill + gentle crevice shading
    gy, gx = np.gradient(h)
    slope = np.sqrt(gx * gx + gy * gy)
    normal_len = np.sqrt(gx * gx + gy * gy + 0.72 * 0.72)
    nx = -gx / normal_len
    ny = -gy / normal_len
    nz = 0.72 / normal_len

    # NW light (-0.65, -0.55, 0.52), NE secondary fill (0.55, -0.45, 0.70)
    nw = np.clip(nx * -0.65 + ny * -0.55 + nz * 0.52, 0.0, 1.0)
    ne = np.clip(nx * 0.55 + ny * -0.45 + nz * 0.70, 0.0, 1.0)
    shade = np.clip(0.56 + nw * 0.46 + ne * 0.16 - np.clip(slope * 0.14, 0.0, 0.18), 0.46, 1.15)

    # Curvature / Laplacian crevice ambient occlusion (subtle, no black bands)
    gyy, _ = np.gradient(gy)
    _, gxx = np.gradient(gx)
    curvature = np.clip(gxx + gyy, -0.20, 0.20)
    shade = np.clip(shade + curvature * 0.18, 0.44, 1.18)

    # Fine multi-scale paper/topo grain
    grain = fractal_noise(MAP_SIZE, [(32, 0.45), (128, 0.30), (512, 0.25)])

    # Rich National-Park / RDR2-Meets-Tactical Hypsometric Tint (warm meadow sage -> olive slope -> ochre highland -> weathered slate)
    h_norm = np.clip((h + 2.0) / 40.0, 0.0, 1.0)
    stops = np.array([0.0, 0.14, 0.35, 0.62, 0.84, 1.0], dtype=np.float32)
    r_stops = np.array([104.0, 114.0, 126.0, 148.0, 158.0, 144.0], dtype=np.float32)
    g_stops = np.array([124.0, 134.0, 136.0, 142.0, 144.0, 136.0], dtype=np.float32)
    b_stops = np.array([90.0,  94.0,  92.0,  106.0, 120.0, 126.0], dtype=np.float32)

    r = np.interp(h_norm, stops, r_stops)
    g = np.interp(h_norm, stops, g_stops)
    b = np.interp(h_norm, stops, b_stops)

    # Organic shaded canopy woodland wash over forested elevations (1m..30m outside creek)
    canopy_noise = fractal_noise(MAP_SIZE, [(64, 0.50), (192, 0.35), (512, 0.15)])
    forest_band = np.clip((dist_to_creek - 15.0) / 14.0, 0.0, 1.0) * np.clip(1.0 - np.abs(h - 11.0) / 20.0, 0.25, 1.0)
    wood_patch = np.clip((canopy_noise + 0.05) * 4.2, 0.0, 1.0) * forest_band
    r -= wood_patch * 34.0
    g -= wood_patch * 16.0
    b -= wood_patch * 30.0

    # Apply Swiss hillshading + warm highlight bias on sunlit NW slopes
    r = r * shade + nw * 12.0 + grain * 12.0
    g = g * shade + nw * 10.0 + grain * 11.0
    b = b * shade + ne * 6.0 + grain * 10.0

    # Braided creek gravel bar bank + crystal alpine teal channel
    gravel_bank = np.clip(1.0 - np.abs(dist_to_creek - 11.8) / 4.5, 0.0, 1.0)
    r = r * (1.0 - gravel_bank * 0.55) + 158.0 * (gravel_bank * 0.55)
    g = g * (1.0 - gravel_bank * 0.55) + 146.0 * (gravel_bank * 0.55)
    b = b * (1.0 - gravel_bank * 0.55) + 122.0 * (gravel_bank * 0.55)

    water_depth = np.clip(1.0 - dist_to_creek / 9.8, 0.0, 1.0)
    water_edge = np.clip(1.0 - dist_to_creek / 10.6, 0.0, 1.0)
    # Shallow bank teal -> deep river indigo-teal
    wr = 84.0 * (1.0 - water_depth) + 42.0 * water_depth
    wg = 158.0 * (1.0 - water_depth) + 108.0 * water_depth
    wb = 172.0 * (1.0 - water_depth) + 134.0 * water_depth
    r = r * (1.0 - water_edge) + wr * water_edge
    g = g * (1.0 - water_edge) + wg * water_edge
    b = b * (1.0 - water_edge) + wb * water_edge

    # Crisp Multi-Weight Anti-Aliased Topographical Contours (2.5m minor, 10m index)
    minor_step = 2.5
    major_step = 10.0
    minor_phase = np.abs(np.mod(h + minor_step * 0.5, minor_step) - minor_step * 0.5)
    major_phase = np.abs(np.mod(h + major_step * 0.5, major_step) - major_step * 0.5)
    grad_mag = np.sqrt(gx * gx + gy * gy) + 1e-4
    minor_line = np.clip(1.0 - (minor_phase / (grad_mag * 0.95)), 0.0, 1.0)
    major_line = np.clip(1.0 - (major_phase / (grad_mag * 1.55)), 0.0, 1.0)

    dry_mask = np.clip((dist_to_creek - 9.2) / 4.0, 0.0, 1.0)
    minor_line *= dry_mask * 0.36
    major_line *= dry_mask * 0.78

    r = r * (1.0 - minor_line) + 52.0 * minor_line
    g = g * (1.0 - minor_line) + 46.0 * minor_line
    b = b * (1.0 - minor_line) + 34.0 * minor_line

    r = r * (1.0 - major_line) + 34.0 * major_line
    g = g * (1.0 - major_line) + 30.0 * major_line
    b = b * (1.0 - major_line) + 22.0 * major_line

    # Moody tactical dark border vignette
    u = np.linspace(-1.0, 1.0, MAP_SIZE, dtype=np.float32)
    vx, vy = np.meshgrid(u, u)
    edge_dist = np.maximum(np.abs(vx), np.abs(vy))
    vignette = np.clip((edge_dist - 0.84) / 0.18, 0.0, 1.0)
    r = r * (1.0 - vignette * 0.52) + 18.0 * (vignette * 0.52)
    g = g * (1.0 - vignette * 0.52) + 21.0 * (vignette * 0.52)
    b = b * (1.0 - vignette * 0.52) + 19.0 * (vignette * 0.52)

    rgb = np.stack([np.clip(r, 0, 255), np.clip(g, 0, 255), np.clip(b, 0, 255)], axis=-1).astype(np.uint8)
    img = Image.fromarray(rgb, mode="RGB").convert("RGBA")
    draw = ImageDraw.Draw(img, "RGBA")

    # Crisp Creek Shorelines + Subtle Current Centerline
    left_bank, right_bank, center_stream = [], [], []
    for sx in range(-495, 500, 4):
        cy_m = 12.0 * math.sin(sx * 0.015)
        left_bank.append(world_to_px(sx, cy_m + 9.4))
        right_bank.append(world_to_px(sx, cy_m - 9.4))
        center_stream.append(world_to_px(sx, cy_m))
    draw.line(left_bank, fill=(28, 52, 58, 220), width=2)
    draw.line(right_bank, fill=(28, 52, 58, 220), width=2)
    for idx in range(0, len(center_stream) - 4, 6):
        draw.line([center_stream[idx], center_stream[idx + 2]], fill=(164, 218, 228, 130), width=2)

    # Old Highway Route Alignment + Broken Approaches + Foot Trail Spur
    def draw_dashed_route(pts_m, color, width=3):
        px_pts = [world_to_px(x, y) for x, y in pts_m]
        for i in range(len(px_pts) - 1):
            x0, y0 = px_pts[i]
            x1, y1 = px_pts[i + 1]
            dist = math.hypot(x1 - x0, y1 - y0)
            steps = max(2, int(dist / 14.0))
            for s in range(0, steps, 2):
                f0 = s / float(steps)
                f1 = min(1.0, (s + 0.72) / float(steps))
                draw.line([
                    (x0 + (x1 - x0) * f0, y0 + (y1 - y0) * f0),
                    (x0 + (x1 - x0) * f1, y0 + (y1 - y0) * f1),
                ], fill=color, width=width)

    # Old broken highway axis (N-S near x=0)
    draw.line([world_to_px(0, -145), world_to_px(0, 12)], fill=(76, 74, 70, 185), width=7)
    draw.line([world_to_px(0, 46), world_to_px(0, 165)], fill=(76, 74, 70, 185), width=7)
    # Footpaths connecting landmarks
    draw_dashed_route([(0, -200), (-36, -135), (-18, -55), (0, 30), (14, 105), (24, 180)], (224, 198, 146, 175), width=3)
    draw_dashed_route([(-18, -55), (-92, -62), (-160, -60)], (224, 198, 146, 175), width=3)

    # Fine organic tree-crown stipple clusters (dark deep-pine silhouette instead of pale dots)
    py_rng = random.Random(2026)
    landmarks_m = [(0, -200), (-160, -60), (0, 30), (24, 180)]
    for _ in range(1350):
        tx = py_rng.uniform(-475, 475)
        ty = py_rng.uniform(-475, 475)
        creek_d = abs(ty - 12.0 * math.sin(tx * 0.015))
        if creek_d < 16.5:
            continue
        if any(math.hypot(tx - lx, ty - ly) < 34.0 for lx, ly in landmarks_m):
            continue
        px, py = world_to_px(tx, ty)
        rad = py_rng.uniform(2.2, 4.4)
        draw.ellipse([px - rad + 1.5, py - rad + 1.5, px + rad + 1.5, py + rad + 1.5], fill=(16, 22, 14, 105))
        tone = py_rng.randint(0, 16)
        draw.ellipse([px - rad, py - rad, px + rad, py + rad], fill=(38 + tone, 58 + tone, 34 + tone // 2, 175))

    # Crisp tactical grid lines (every 100m, stronger every 200m) + margin ticks
    font_grid = get_font(SANS_FONT, 16)
    for gm in range(-400, 401, 100):
        gx_px, _ = world_to_px(gm, 0)
        _, gy_px = world_to_px(0, gm)
        major = (gm % 200 == 0)
        alpha_grid = 56 if major else 24
        draw.line([(gx_px, 32), (gx_px, MAP_SIZE - 32)], fill=(230, 224, 204, alpha_grid), width=1)
        draw.line([(32, gy_px), (MAP_SIZE - 32, gy_px)], fill=(230, 224, 204, alpha_grid), width=1)
        if major:
            draw.text((gx_px, 22), f"{gm:+d}m", font=font_grid, fill=(214, 206, 184, 185), anchor="mt")

    # Crisp double tactical perimeter hairlines
    draw.rectangle([16, 16, MAP_SIZE - 16, MAP_SIZE - 16], outline=(168, 146, 108, 190), width=2)
    draw.rectangle([28, 28, MAP_SIZE - 28, MAP_SIZE - 28], outline=(98, 104, 96, 130), width=1)

    # Vector-sharp Landmark Badges & Bilingual Labels
    font_title = get_font(SANS_FONT, 22)
    font_sub = get_font(SANS_FONT, 15)
    draw_landmark_sketch_and_label(draw, 0, -200, "14号休眠舱", "Cryo-Vault · 2m", "vault", font_title, font_sub)
    draw_landmark_sketch_and_label(draw, -160, -60, "西岭瞭望塔", "Lookout · 25m", "tower", font_title, font_sub)
    draw_landmark_sketch_and_label(draw, 0, 30, "坍塌公路桥", "Ford Crossing", "bridge", font_title, font_sub)
    draw_landmark_sketch_and_label(draw, 24, 180, "北岸锻造营", "Homestead", "cabin", font_title, font_sub)

    # Creek label & minimal corner scale bar
    font_creek = get_font(SANS_FONT, 20)
    cx_m, cy_m = world_to_px(210, 12.0 * math.sin(210 * 0.015) - 22)
    draw.text((cx_m, cy_m), "雾杉冰河 FOGGY CREEK", font=font_creek, fill=(176, 222, 232, 210), anchor="mm")

    sb_x0 = 56
    sb_y = MAP_SIZE - 62
    px_per_100m = int(100.0 / 1000.0 * MAP_SIZE)
    draw.rounded_rectangle([sb_x0 - 14, sb_y - 28, sb_x0 + px_per_100m + 20, sb_y + 20], radius=6, fill=(14, 17, 15, 195), outline=(142, 124, 92, 150), width=1)
    draw.rectangle([sb_x0, sb_y, sb_x0 + px_per_100m, sb_y + 7], fill=(205, 146, 62, 230))
    f_sb = get_font(SANS_FONT, 16)
    draw.text((sb_x0, sb_y - 12), "0", font=f_sb, fill=(224, 218, 200, 225), anchor="mm")
    draw.text((sb_x0 + px_per_100m, sb_y - 12), "100m", font=f_sb, fill=(224, 218, 200, 225), anchor="mm")

    out_path = os.path.join(OUT_DIR, "T_UI_ValleyMap_HandDrawn.png")
    img.save(out_path)
    print(f"[SAVED] {out_path} ({img.size})")
    return out_path


if __name__ == "__main__":
    generate_map()
