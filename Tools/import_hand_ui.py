# Hand-drawn UI images: every Export/Textures/UI/HandDrawn/T_HD_*.png (Export/Blender/scripts/textures/prep_hand_ui.py)
# -> /Game/UI/HandDrawn (UI group, no mips, uncompressed RGBA, sRGB). Loaded by name in HandDrawnUI.cpp (always cooked).
# Editor closed:
#   UnrealEditor-Cmd.exe <uproject> -run=pythonscript -script="<abs/forward/slash>/Tools/import_hand_ui.py" -unattended -nosplash -stdout
import glob
import os
import unreal

PROJ = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
SRC = os.path.join(PROJ, "Export", "Textures", "UI", "HandDrawn")
DEST = "/Game/UI/HandDrawn"
eal = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
log = lambda m: unreal.log_warning("HANDUIIMP " + m)

for path in sorted(glob.glob(os.path.join(SRC, "T_HD_*.png"))):
    asset = os.path.splitext(os.path.basename(path))[0]
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", path)
    task.set_editor_property("destination_path", DEST)
    task.set_editor_property("automated", True)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("save", False)
    tools.import_asset_tasks([task])
    tex = unreal.load_asset(f"{DEST}/{asset}")
    if not tex:
        log(f"FAILED {asset}")
        continue
    tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_EDITOR_ICON)
    tex.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_UI)
    tex.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
    tex.set_editor_property("srgb", True)
    eal.save_asset(f"{DEST}/{asset}", only_if_is_dirty=False)
    log(f"ok {asset}")
log("done")
