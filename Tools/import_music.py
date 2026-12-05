# Imports only the music loops (the user's tracks) -> /Game/Audio/Combat/<Name>/SFX_<Name>_01, marked looping.
# Sources: Export/Sounds/Music/*.m4a converted with ffmpeg (48 kHz mono 16-bit, 20/50 ms edge fades) to
#   Export/Sounds/Combat/TitleMusic/SFX_TitleMusic_01.wav      ("Start theme")
#   Export/Sounds/Combat/LastBossMusic/SFX_LastBossMusic_01.wav ("Danza de las")
# Headless, editor closed:
#   UnrealEditor-Cmd.exe <uproject> -ExecutePythonScript="<abs/forward/slash/path>" -unattended -nullrhi -nosplash -stdout
import os
import unreal

PROJ = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
eal = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
log = lambda m: unreal.log_warning("MUSIC " + m)

for name in ["TitleMusic", "LastBossMusic"]:
    src = os.path.join(PROJ, "Export", "Sounds", "Combat", name, f"SFX_{name}_01.wav")
    dest = f"/Game/Audio/Combat/{name}"
    t = unreal.AssetImportTask()
    t.set_editor_property("filename", src); t.set_editor_property("destination_path", dest)
    t.set_editor_property("automated", True); t.set_editor_property("replace_existing", True)
    t.set_editor_property("save", True)
    tools.import_asset_tasks([t])
    path = f"{dest}/SFX_{name}_01"
    wave = unreal.load_asset(path)
    if wave:
        wave.set_editor_property("looping", True)
        eal.save_asset(path, only_if_is_dirty=False)
        log(f"{name}: OK duration={wave.get_editor_property('duration'):.1f}s looping={wave.get_editor_property('looping')}")
    else:
        log(f"{name}: FAILED")

unreal.SystemLibrary.quit_editor()
