# Title screen images: Export/Textures/Title/T_Title_*.png (from Export/Blender/scripts/textures/prep_title_images.py)
# -> /Game/UI/Title (UI group, no mips, uncompressed RGBA). Loaded by path in TitleScreenWidget.cpp (always cooked).
# Editor closed:
#   UnrealEditor-Cmd.exe <uproject> -run=pythonscript -script="<abs/forward/slash>/Tools/import_title_images.py" -unattended -nosplash -stdout
import os
import unreal

PROJ = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
SRC = os.path.join(PROJ, "Export", "Textures", "Title")
DEST = "/Game/UI/Title"
eal = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
log = lambda m: unreal.log_warning("TITLEIMG " + m)

for name in ("Logo", "NewGame", "Continue", "Setting", "QuitGame"):
    asset = f"T_Title_{name}"
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", os.path.join(SRC, asset + ".png"))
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
    log(f"ok {asset} {tex.blueprint_get_size_x()}x{tex.blueprint_get_size_y()}")
log("done")
