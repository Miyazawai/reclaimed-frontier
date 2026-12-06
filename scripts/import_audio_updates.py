r"""Import Milestone 2 procedural WAVs into /Game/Assets/Audio/ and mark loop stems.

Run:
UnrealEditor-Cmd.exe D:\ReclaimedFrontier\.scratch\AssetBuilder\ReclaimedFrontier.uproject
    -run=pythonscript -script="D:\ReclaimedFrontier\scripts\import_audio_updates.py"
"""
import os
import unreal

RAW_AUDIO = r"D:\ReclaimedFrontier\.scratch\RawAssets\Audio"
AUDIO_DIR = "/Game/Assets/Audio"

eal = unreal.EditorAssetLibrary
asset_tools = unreal.AssetToolsHelpers.get_asset_tools()


def import_all_audio():
    wavs = sorted(os.path.join(RAW_AUDIO, f) for f in os.listdir(RAW_AUDIO) if f.lower().endswith(".wav"))
    tasks = []
    for src in wavs:
        t = unreal.AssetImportTask()
        t.filename = src
        t.destination_path = AUDIO_DIR
        t.automated = True
        t.save = True
        t.replace_existing = True
        tasks.append(t)
    if tasks:
        asset_tools.import_asset_tasks(tasks)

    loop_count = 0
    for asset_path in eal.list_assets(AUDIO_DIR, recursive=True):
        clean = asset_path.split(".")[0]
        sw = eal.load_asset(clean)
        if isinstance(sw, unreal.SoundWave):
            low = clean.lower()
            should_loop = any(k in low for k in ("loop", "mus_", "wind", "creek", "crackle"))
            sw.set_editor_property("looping", should_loop)
            eal.save_asset(clean, only_if_is_dirty=False)
            if should_loop:
                loop_count += 1
    unreal.log(f"[RF_AUDIO] Imported {len(wavs)} WAVs, configured looping on {loop_count} cues")


if __name__ == "__main__":
    import_all_audio()
