"""Slice verified 3x3 AI item icon sheets into 256x256 transparent RGBA PNGs."""

from pathlib import Path
from collections import deque
import numpy as np
from PIL import Image, ImageDraw, ImageFilter

OUT_DIR = Path(r"D:\ReclaimedFrontier\.scratch\RawAssets\UI_And_VFX")
OUT_DIR.mkdir(parents=True, exist_ok=True)

SHEET_1 = Path(
    r"C:\Users\Miyazawa i\.gemini\antigravity\brain\f739f29c-7946-4e67-bc94-8e893212cf12\survival_inventory_icons_3x3_clean_1796564612877.jpg"
)
SHEET_2 = Path(
    r"C:\Users\Miyazawa i\.gemini\antigravity\brain\f739f29c-7946-4e67-bc94-8e893212cf12\survival_icons_grid_weapons_wood_1796564705429.jpg"
)

# Row-major 3x3 mapping matching visual inspection of each sheet.
NAMES_1 = [
    "T_UI_Item_CookedMeat",
    "T_UI_Item_RawMeat",
    "T_UI_Item_Berry",
    "T_UI_Item_Water",
    "T_UI_Item_Bandage",
    "T_UI_Item_Splint",
    "T_UI_Item_Stew",
    "T_UI_Item_Herb",
    "T_UI_Item_StoneAxe",
]

NAMES_2 = [
    "T_UI_Item_FireDrill",
    "T_UI_Item_Torch",
    "T_UI_Item_Bow",
    "T_UI_Item_Spear",
    "T_UI_Item_Arrow",
    "T_UI_Item_IronAxe",
    "T_UI_Item_Pack",
    "T_UI_Item_Log",
    "T_UI_Item_Stick",
]


def remove_dark_background(cell_rgb: Image.Image) -> Image.Image:
    """Flood-fill dark studio background from cell edges + smooth alpha feather."""
    arr = np.asarray(cell_rgb.convert("RGB"), dtype=np.float32)
    h, w, _ = arr.shape

    # Sample border pixels to estimate the studio backdrop color (#0C0F0E-ish).
    border = np.concatenate(
        [arr[0, :], arr[-1, :], arr[:, 0], arr[:, -1]],
        axis=0,
    )
    bg_color = np.median(border, axis=0)

    # Color distance to backdrop & max channel brightness
    diff = np.linalg.norm(arr - bg_color[None, None, :], axis=2)
    luma = 0.2126 * arr[:, :, 0] + 0.7152 * arr[:, :, 1] + 0.0722 * arr[:, :, 2]

    # Candidate background pixels: close to dark backdrop color and very dark.
    bg_candidate = (diff < 24.0) & (luma < 42.0)

    visited = np.zeros((h, w), dtype=bool)
    q = deque()
    for x in range(w):
        for y in (0, h - 1):
            if bg_candidate[y, x] and not visited[y, x]:
                visited[y, x] = True
                q.append((y, x))
    for y in range(h):
        for x in (0, w - 1):
            if bg_candidate[y, x] and not visited[y, x]:
                visited[y, x] = True
                q.append((y, x))

    while q:
        cy, cx = q.popleft()
        for dy, dx in ((-1, 0), (1, 0), (0, -1), (0, 1)):
            ny, nx = cy + dy, cx + dx
            if 0 <= ny < h and 0 <= nx < w and not visited[ny, nx]:
                if bg_candidate[ny, nx]:
                    visited[ny, nx] = True
                    q.append((ny, nx))

    # Build continuous alpha around boundary to avoid harsh jagged dark fringes.
    alpha = np.where(visited, 0.0, 255.0).astype(np.float32)
    alpha_img = Image.fromarray(alpha.astype(np.uint8), mode="L")
    # Slight blur on alpha edge then tighten to eliminate backdrop halo while keeping AA.
    blurred = np.asarray(alpha_img.filter(ImageFilter.GaussianBlur(radius=1.1)), dtype=np.float32)
    # Keep interior fully opaque where not adjacent to background.
    alpha_final = np.where(visited, np.clip((blurred - 90.0) * 1.4, 0, 255), np.clip(blurred * 1.2, 180, 255))
    # Any pixel deep inside non-visited gets 255.
    eroded_fg = Image.fromarray(np.where(visited, 0, 255).astype(np.uint8), mode="L").filter(
        ImageFilter.MinFilter(size=3)
    )
    eroded_mask = np.asarray(eroded_fg) > 200
    alpha_final = np.where(eroded_mask, 255.0, alpha_final)
    alpha_final = np.clip(alpha_final, 0, 255).astype(np.uint8)

    rgba = np.dstack([arr.astype(np.uint8), alpha_final])
    img = Image.fromarray(rgba, mode="RGBA")

    # Tightly crop to non-transparent bbox and center inside 256x256 with clean padding.
    bbox = img.getbbox()
    if bbox:
        cropped = img.crop(bbox)
        cw, ch = cropped.size
        target_box = 216  # 20px margin each side inside 256x256
        scale = min(target_box / max(1, cw), target_box / max(1, ch))
        nw = max(1, int(round(cw * scale)))
        nh = max(1, int(round(ch * scale)))
        resized = cropped.resize((nw, nh), Image.Resampling.LANCZOS)
        canvas = Image.new("RGBA", (256, 256), (0, 0, 0, 0))
        canvas.paste(resized, ((256 - nw) // 2, (256 - nh) // 2), resized)
        return canvas
    return img.resize((256, 256), Image.Resampling.LANCZOS)


def slice_sheet(sheet_path: Path, names: list[str]) -> list[Path]:
    src = Image.open(sheet_path).convert("RGB")
    w, h = src.size
    cell_w = w / 3.0
    cell_h = h / 3.0
    # Trim 4% inside each cell border to exclude any faint grid edge artifacts.
    margin_x = cell_w * 0.04
    margin_y = cell_h * 0.04
    outputs = []
    for idx, name in enumerate(names):
        r = idx // 3
        c = idx % 3
        x0 = int(round(c * cell_w + margin_x))
        y0 = int(round(r * cell_h + margin_y))
        x1 = int(round((c + 1) * cell_w - margin_x))
        y1 = int(round((r + 1) * cell_h - margin_y))
        cell = src.crop((x0, y0, x1, y1))
        out_img = remove_dark_background(cell)
        out_path = OUT_DIR / f"{name}.png"
        out_img.save(out_path, "PNG")
        outputs.append(out_path)
        print(f"Saved {out_path} ({out_img.size})")
    return outputs


def build_contact_sheet(paths: list[Path], out_path: Path, cols: int = 6):
    rows = (len(paths) + cols - 1) // cols
    cell = 200
    sheet = Image.new("RGBA", (cols * cell, rows * cell), (18, 22, 20, 255))
    draw = ImageDraw.Draw(sheet)
    for idx, p in enumerate(paths):
        r = idx // cols
        c = idx % cols
        ox, oy = c * cell, r * cell
        draw.rectangle([ox + 4, oy + 4, ox + cell - 4, oy + cell - 4], fill=(28, 32, 30, 255), outline=(70, 78, 72, 255))
        icon = Image.open(p).convert("RGBA").resize((156, 156), Image.Resampling.LANCZOS)
        sheet.paste(icon, (ox + 22, oy + 12), icon)
        label = p.stem.replace("T_UI_Item_", "")
        draw.text((ox + 12, oy + 174), label, fill=(225, 220, 205, 255))
    sheet.convert("RGB").save(out_path, "PNG")
    print(f"Contact sheet written: {out_path}")


BLENDER_NAMES = [
    "T_UI_Item_Stone",
    "T_UI_Item_Vine",
    "T_UI_Item_Rope",
    "T_UI_Item_IronOre",
    "T_UI_Item_IronIngot",
    "T_UI_Item_Leather",
    "T_UI_Item_Tarp",
    "T_UI_Item_Bone",
    "T_UI_Item_Campfire",
]


def normalize_blender_icon(path: Path):
    """Tightly crop transparent studio render, add subtle shadow, and center in 256x256."""
    if not path.exists():
        return
    src = Image.open(path).convert("RGBA")
    bbox = src.getbbox()
    if bbox:
        cropped = src.crop(bbox)
        cw, ch = cropped.size
        target_box = 216
        scale = min(target_box / max(1, cw), target_box / max(1, ch))
        nw = max(1, int(round(cw * scale)))
        nh = max(1, int(round(ch * scale)))
        resized = cropped.resize((nw, nh), Image.Resampling.LANCZOS)
        canvas = Image.new("RGBA", (256, 256), (0, 0, 0, 0))
        ox = (256 - nw) // 2
        oy = (256 - nh) // 2
        # Soft ground studio drop shadow matching Batch 1 & 2 studio look
        alpha = resized.split()[3]
        shadow = Image.new("RGBA", resized.size, (0, 0, 0, 145))
        shadow.putalpha(alpha.filter(ImageFilter.GaussianBlur(radius=4)))
        canvas.alpha_composite(shadow, (ox, min(255 - nh, oy + 5)))
        canvas.alpha_composite(resized, (ox, oy))
        canvas.save(path, "PNG")
        print(f"Normalized Blender icon {path.name} -> {canvas.size}")


def main():
    p1 = slice_sheet(SHEET_1, NAMES_1)
    p2 = slice_sheet(SHEET_2, NAMES_2)
    for bname in BLENDER_NAMES:
        normalize_blender_icon(OUT_DIR / f"{bname}.png")
    all_paths = sorted(OUT_DIR.glob("T_UI_Item_*.png"))
    build_contact_sheet(all_paths, Path(r"D:\ReclaimedFrontier\.scratch\icon_contact_sheet.png"))
    print(f"Processed {len(p1) + len(p2)} AI icons + {len(BLENDER_NAMES)} Blender icons; total icons in dir = {len(all_paths)}")


if __name__ == "__main__":
    main()
