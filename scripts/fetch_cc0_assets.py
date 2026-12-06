import concurrent.futures
import json
import os
import pathlib
import sys
import time
import urllib.request

ROOT = pathlib.Path(r"D:\ReclaimedFrontier\.scratch\RawAssets")
TEX_DIR = ROOT / "Textures"
MESH_DIR = ROOT / "Meshes"
TEX_DIR.mkdir(parents=True, exist_ok=True)
MESH_DIR.mkdir(parents=True, exist_ok=True)

HEADERS = {"User-Agent": "ReclaimedFrontier-AssetPipeline/1.0"}

TEXTURES = [
    "aerial_grass_rock",
    "brown_mud_leaves_01",
    "dry_river_pebbles",
    "aerial_rocks_02",
    "concrete_moss",
    "corrugated_iron_02",
    "brown_planks_04",
    "bark_brown_02",
    "fabric_leather_01",
]

MODELS = [
    "fir_tree_01",
    "fir_sapling_medium",
    "fir_sapling",
    "fern_02",
    "grass_medium_01",
    "boulder_01",
    "coast_land_rocks_02",
    "coast_rocks_01",
    "coastal_cliff_01",
    "dead_tree_trunk",
    "covered_car",
    "barrel_stove",
    "ceramic_pot",
    "metal_toolbox",
    "medical_box",
    "barrel_03",
    "handsaw_wood",
    "cross_pein_hammer",
]


def fetch_json(url: str) -> dict:
    req = urllib.request.Request(url, headers=HEADERS)
    with urllib.request.urlopen(req, timeout=25) as resp:
        return json.loads(resp.read().decode("utf-8"))


def download_file(url: str, dest: pathlib.Path) -> str:
    dest.parent.mkdir(parents=True, exist_ok=True)
    if dest.exists() and dest.stat().st_size > 0:
        return f"SKIP {dest.name}"
    last_err = None
    for attempt in range(4):
        try:
            tmp = dest.with_suffix(dest.suffix + ".part")
            req = urllib.request.Request(url, headers=HEADERS)
            with urllib.request.urlopen(req, timeout=35) as resp:
                chunks = []
                while True:
                    chunk = resp.read(65536)
                    if not chunk:
                        break
                    chunks.append(chunk)
                data = b"".join(chunks)
            with open(tmp, "wb") as f:
                f.write(data)
            tmp.replace(dest)
            return f"OK   {dest.name} ({len(data)//1024} KB)"
        except Exception as e:
            last_err = e
            time.sleep(1.0 * (attempt + 1))
    raise RuntimeError(f"Failed after retries: {last_err}")


def collect_texture_tasks(asset_id: str):
    data = fetch_json(f"https://api.polyhaven.com/files/{asset_id}")
    tasks = []
    # Pick Diffuse, nor_gl, and arm (or rough) at 2k (fallback 1k) jpg/png
    for map_key in ("Diffuse", "nor_gl", "arm", "Rough", "AO"):
        if map_key not in data:
            continue
        res_block = data[map_key].get("2k") or data[map_key].get("1k")
        if not res_block:
            continue
        fmt_block = res_block.get("png") or res_block.get("jpg")
        if not fmt_block or "url" not in fmt_block:
            continue
        url = fmt_block["url"]
        ext = pathlib.Path(url).suffix or ".jpg"
        tasks.append((url, TEX_DIR / asset_id / f"{asset_id}_{map_key}{ext}"))
    return tasks


def collect_model_tasks(asset_id: str):
    data = fetch_json(f"https://api.polyhaven.com/files/{asset_id}")
    tasks = []
    gltf_root = data.get("gltf")
    if not gltf_root:
        fbx_root = data.get("fbx")
        if not fbx_root:
            return tasks
        res_block = fbx_root.get("2k") or fbx_root.get("1k")
        if res_block and "fbx" in res_block:
            fbx_info = res_block["fbx"]
            tasks.append((fbx_info["url"], MESH_DIR / asset_id / f"{asset_id}.fbx"))
            for rel, info in fbx_info.get("include", {}).items():
                tasks.append((info["url"], MESH_DIR / asset_id / rel))
        return tasks

    res_block = gltf_root.get("2k") or gltf_root.get("1k")
    if not res_block or "gltf" not in res_block:
        return tasks
    gltf_info = res_block["gltf"]
    tasks.append((gltf_info["url"], MESH_DIR / asset_id / f"{asset_id}.gltf"))
    for rel, info in gltf_info.get("include", {}).items():
        tasks.append((info["url"], MESH_DIR / asset_id / rel))
    return tasks


def main():
    all_tasks = []
    print(f"Fetching manifests for {len(TEXTURES)} PBR textures and {len(MODELS)} 3D models...")
    with concurrent.futures.ThreadPoolExecutor(max_workers=8) as pool:
        tex_futs = [pool.submit(collect_texture_tasks, tid) for tid in TEXTURES]
        mod_futs = [pool.submit(collect_model_tasks, mid) for mid in MODELS]
        for fut in tex_futs + mod_futs:
            try:
                all_tasks.extend(fut.result())
            except Exception as e:
                print(f"Manifest warn: {e}", file=sys.stderr)

    print(f"Downloading {len(all_tasks)} files into {ROOT} ...", flush=True)
    failures = 0
    with concurrent.futures.ThreadPoolExecutor(max_workers=4) as pool:
        dl_futs = {pool.submit(download_file, url, dst): dst for url, dst in all_tasks}
        for fut in concurrent.futures.as_completed(dl_futs):
            dst = dl_futs[fut]
            try:
                msg = fut.result()
                if msg.startswith("OK"):
                    print(msg, flush=True)
            except Exception as e:
                failures += 1
                print(f"FAIL {dst}: {e}", file=sys.stderr, flush=True)

    print(f"Done. Total files queued: {len(all_tasks)}, failures: {failures}")
    if failures > 0:
        sys.exit(1)


if __name__ == "__main__":
    main()
