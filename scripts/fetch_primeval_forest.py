"""Fetch additional Poly Haven 2K glTF assets for the primeval forest pass.

Downloads into D:\\ReclaimedFrontier\\.scratch\\RawAssets\\Meshes\\<asset_id>\\.
Poly Haven assets are CC0.
"""
import json
import os
import sys
import urllib.request
from concurrent.futures import ThreadPoolExecutor

ROOT = r"D:\ReclaimedFrontier\.scratch\RawAssets\Meshes"
ASSETS = [
    "pine_tree_01", "pine_sapling_medium", "pine_sapling_small", "jacaranda_tree",
    "calathea_orbifolia_01", "anthurium_botany_01", "weed_plant_02", "celandine_01",
    "dandelion_01", "periwinkle_plant", "shrub_sorrel_01", "dead_tree_trunk_02",
    "dry_branches_medium_01", "root_cluster_01", "root_cluster_02", "rock_07", "rock_09",
]
UA = {"User-Agent": "ReclaimedFrontier-AssetFetcher/1.0"}


def get(url):
    req = urllib.request.Request(url, headers=UA)
    with urllib.request.urlopen(req, timeout=120) as r:
        return r.read()


def download(url, dest):
    if os.path.exists(dest) and os.path.getsize(dest) > 0:
        return
    os.makedirs(os.path.dirname(dest), exist_ok=True)
    data = get(url)
    tmp = dest + ".part"
    with open(tmp, "wb") as f:
        f.write(data)
    os.replace(tmp, dest)


def fetch(asset_id):
    try:
        files = json.loads(get(f"https://api.polyhaven.com/files/{asset_id}"))
        gltf = files["gltf"]
        res = "2k" if "2k" in gltf else sorted(gltf.keys())[0]
        entry = gltf[res]["gltf"]
        out_dir = os.path.join(ROOT, asset_id)
        main_name = os.path.basename(entry["url"])
        download(entry["url"], os.path.join(out_dir, main_name))
        for rel, info in entry.get("include", {}).items():
            download(info["url"], os.path.join(out_dir, rel.replace("/", os.sep)))
        return f"OK   {asset_id} ({res}) -> {main_name}"
    except Exception as e:  # noqa: BLE001
        return f"FAIL {asset_id}: {e}"


def fetch_alpha_maps(asset_id):
    """Poly Haven glTF ships leaf diffuse as JPG (no alpha). The opacity lives in
    separate *_alpha maps - without them leaf cards render as solid quads or vanish."""
    try:
        files = json.loads(get(f"https://api.polyhaven.com/files/{asset_id}"))
        got = []
        for key, val in files.items():
            if "alpha" not in key or not isinstance(val, dict):
                continue
            res = "2k" if "2k" in val else sorted(val.keys())[0]
            fmt = val[res].get("png") or val[res].get("jpg")
            if not fmt:
                continue
            url = fmt["url"]
            name = f"{asset_id}_{key}_{res}{os.path.splitext(url)[1]}" if key != "alpha" else f"{asset_id}_alpha_{res}{os.path.splitext(url)[1]}"
            download(url, os.path.join(ROOT, asset_id, "alpha", name))
            got.append(key)
        return f"ALPHA {asset_id}: {got}" if got else None
    except Exception as e:  # noqa: BLE001
        return f"ALPHA-SKIP {asset_id}: {e}"


if __name__ == "__main__":
    with ThreadPoolExecutor(max_workers=6) as ex:
        results = list(ex.map(fetch, ASSETS))
    for r in results:
        print(r)
    all_ids = sorted(d for d in os.listdir(ROOT) if os.path.isdir(os.path.join(ROOT, d)))
    with ThreadPoolExecutor(max_workers=8) as ex:
        for r in ex.map(fetch_alpha_maps, all_ids):
            if r:
                print(r)
    sys.exit(1 if any(r.startswith("FAIL") for r in results) else 0)
