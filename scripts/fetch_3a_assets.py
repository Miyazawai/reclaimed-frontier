import concurrent.futures
import json
import os
import time
import urllib.request

ROOT = r"D:\ReclaimedFrontier\.scratch\RawAssets"
TEX_DIR = os.path.join(ROOT, "Textures")
MESH_DIR = os.path.join(ROOT, "Meshes")
ANIMAL_DIR = os.path.join(ROOT, "Animals")
os.makedirs(TEX_DIR, exist_ok=True)
os.makedirs(MESH_DIR, exist_ok=True)
os.makedirs(ANIMAL_DIR, exist_ok=True)

HEADERS = {"User-Agent": "ReclaimedFrontier-3A-Fetcher/2.0"}

TEXTURES_2K = [
    "leafy_grass",
    "forest_floor",
    "leaves_forest_ground",
    "mossy_rock",
    "clean_pebbles",
]

MODELS_2K = [
    # Lush Foliage & Undergrowth
    "island_tree_01",
    "island_tree_02",
    "tree_small_02",
    "shrub_01",
    "shrub_02",
    "shrub_03",
    "shrub_04",
    "nettle_plant",
    "grass_bermuda_01",
    "grass_medium_02",
    "moss_01",
    "tree_stump_01",
    "tree_stump_02",
    "pine_roots",
    "bark_debris_01",
    # Mossy Rocks & Cliffs
    "rock_moss_set_01",
    "rock_moss_set_02",
    "rock_face_01",
    "rock_face_02",
    "mountainside",
    # Real 3D Architecture
    "modular_fort_01",
    "rollershutter_door",
    "modular_airduct_rectangular_01",
    "modular_pipes",
    "power_box_01",
    "security_light",
    "modular_chainlink_fence",
    "concrete_road_barrier",
    "concrete_road_barrier_02",
    "modular_wooden_pier",
    "ladder_sectioned_01",
    "modular_electricity_poles",
    # Real Survival & Homestead Props
    "stone_fire_pit",
    "old_military_crate",
    "ammo_box",
    "propane_tank",
    "Lantern_01",
    "hatchet",
    "crowbar_01",
    "planter_box_01",
    "scandinavian_masonry_heater",
    "WoodenTable_01",
    "pot_enamel_01",
]


def fetch_json(url):
    req = urllib.request.Request(url, headers=HEADERS)
    with urllib.request.urlopen(req, timeout=20) as resp:
        return json.loads(resp.read().decode("utf-8"))


def download_file(url, dest_path, expected_size=0):
    if os.path.exists(dest_path) and (expected_size <= 0 or os.path.getsize(dest_path) == expected_size):
        return True, "cached"
    os.makedirs(os.path.dirname(dest_path), exist_ok=True)
    tmp_path = dest_path + ".part"
    for attempt in range(4):
        try:
            req = urllib.request.Request(url, headers=HEADERS)
            with urllib.request.urlopen(req, timeout=45) as resp, open(tmp_path, "wb") as out:
                while True:
                    chunk = resp.read(1024 * 256)
                    if not chunk:
                        break
                    out.write(chunk)
            os.replace(tmp_path, dest_path)
            return True, "downloaded"
        except Exception as exc:
            if os.path.exists(tmp_path):
                try:
                    os.remove(tmp_path)
                except OSError:
                    pass
            if attempt == 3:
                return False, str(exc)
            time.sleep(1.2 * (attempt + 1))
    return False, "unknown"


def gather_tasks():
    tasks = []
    # Textures
    for tid in TEXTURES_2K:
        data = fetch_json(f"https://api.polyhaven.com/files/{tid}")
        for ch_name in ("Diffuse", "nor_dx", "nor_gl", "ARM", "Rough"):
            if ch_name == "nor_dx":
                continue
            ch = data.get(ch_name)
            if not ch:
                continue
            res = ch.get("2k") or ch.get("1k")
            if not res:
                continue
            fmt = res.get("jpg") or res.get("png")
            if not fmt:
                continue
            url = fmt["url"]
            fname = os.path.basename(url.split("?")[0])
            tasks.append((url, os.path.join(TEX_DIR, tid, fname), fmt.get("size", 0)))

    # Models
    for mid in MODELS_2K:
        data = fetch_json(f"https://api.polyhaven.com/files/{mid}")
        gltf_root = data.get("gltf", {})
        res = gltf_root.get("2k") or gltf_root.get("1k")
        if not res or "gltf" not in res:
            print(f"[WARN] No GLTF for {mid}")
            continue
        entry = res["gltf"]
        main_url = entry["url"]
        main_name = os.path.basename(main_url.split("?")[0])
        tasks.append((main_url, os.path.join(MESH_DIR, mid, main_name), entry.get("size", 0)))
        for rel_path, info in entry.get("include", {}).items():
            tasks.append((info["url"], os.path.join(MESH_DIR, mid, rel_path.replace("/", os.sep)), info.get("size", 0)))

    return tasks


def try_fetch_cc0_animals():
    # Best-effort fetch of CC0 Quaternius Stag/Deer, Wolf, and Rabbit GLBs from public GitHub mirrors
    candidates = {
        "deer.glb": [
            "https://raw.githubusercontent.com/trebeljahr/quaternius-showcase/main/public/models/animals/Deer.glb",
            "https://raw.githubusercontent.com/trebeljahr/quaternius-showcase/main/public/models/animals/Stag.glb",
            "https://raw.githubusercontent.com/danwahl/animasim/main/public/models/Stag.glb",
        ],
        "wolf.glb": [
            "https://raw.githubusercontent.com/trebeljahr/quaternius-showcase/main/public/models/animals/Wolf.glb",
            "https://raw.githubusercontent.com/trebeljahr/quaternius-showcase/main/public/models/animals/Fox.glb",
            "https://raw.githubusercontent.com/danwahl/animasim/main/public/models/Wolf.glb",
        ],
    }
    for out_name, urls in candidates.items():
        dest = os.path.join(ANIMAL_DIR, out_name)
        for u in urls:
            ok, _ = download_file(u, dest, 0)
            if ok and os.path.exists(dest) and os.path.getsize(dest) > 5000:
                print(f"[ANIMAL] Downloaded {out_name} from {u} ({os.path.getsize(dest)} bytes)")
                break


def main():
    print("Querying Poly Haven 3A Asset Catalog...")
    tasks = gather_tasks()
    print(f"Total files queued: {len(tasks)}")
    done = 0
    failed = []
    with concurrent.futures.ThreadPoolExecutor(max_workers=10) as pool:
        futs = {pool.submit(download_file, url, path, sz): path for (url, path, sz) in tasks}
        for fut in concurrent.futures.as_completed(futs):
            path = futs[fut]
            ok, msg = fut.result()
            done += 1
            if not ok:
                failed.append((path, msg))
            if done % 35 == 0 or done == len(tasks):
                print(f"Progress: {done}/{len(tasks)} (failed={len(failed)})")
    try_fetch_cc0_animals()
    if failed:
        for p, m in failed:
            print(f"[FAIL] {p}: {m}")
        raise SystemExit(1)
    print("RF_FETCH_3A_COMPLETE")


if __name__ == "__main__":
    main()
