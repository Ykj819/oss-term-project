# Imports the combat + boss sounds (Export/Sounds/gen_combat_sounds.py, gen_boss_sounds.py) -> /Game/Audio/Combat/<Name>/SFX_<Name>_0N.
# UCombatAudioSubsystem (CombatAudio.h/.cpp) loads them by path at game start. Re-runnable (replaces existing).
# Headless, editor closed:
#   UnrealEditor-Cmd.exe <uproject> -ExecutePythonScript="<abs/forward/slash/path>" -unattended -nullrhi -nosplash -stdout
import glob
import os
import unreal

PROJ = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
SRC = os.path.join(PROJ, "Export", "Sounds", "Combat")
eal = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
log = lambda m: unreal.log_warning("COMBATSFX " + m)
LOOPS = {"StormWind", "BossMusic", "RainLoop", "BonfireLoop", "AmbForest", "AmbCave", "SnowWind", "TitleMusic", "LastBossMusic"}      # played by UBossAudioComponent as looping 2D sounds

total = 0
for folder in sorted(d for d in os.listdir(SRC) if os.path.isdir(os.path.join(SRC, d))):
    files = sorted(glob.glob(os.path.join(SRC, folder, f"SFX_{folder}_*.wav")))
    dest = f"/Game/Audio/Combat/{folder}"
    tasks = []
    for f in files:
        t = unreal.AssetImportTask()
        t.set_editor_property("filename", f); t.set_editor_property("destination_path", dest)
        t.set_editor_property("automated", True); t.set_editor_property("replace_existing", True)
        t.set_editor_property("save", True)
        tasks.append(t)
    tools.import_asset_tasks(tasks)
    names = [os.path.splitext(os.path.basename(f))[0] for f in files]
    if folder in LOOPS:
        for n in names:
            wave = unreal.load_asset(f"{dest}/{n}")
            if wave:
                wave.set_editor_property("looping", True)
                eal.save_asset(f"{dest}/{n}", only_if_is_dirty=False)
                log(f"{n}: looping")
    ok = sum(eal.does_asset_exist(f"{dest}/{n}") for n in names)
    total += ok
    log(f"{folder}: {ok}/{len(files)}")

log(f"done {total} sounds")
unreal.SystemLibrary.quit_editor()
