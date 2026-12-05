# Checks (headless editor, -ExecutePythonScript): the player BP's damage values, and that the level actors the packaged
# game finds by TAG (Bonfire_Main, DisableFence) carry those tags. Loads every World Partition actor whose label or
# class matters, then lists label / class / tags. Prints lines starting with CHECKTAGS.
import unreal

log = lambda m: unreal.log_warning("CHECKTAGS " + m)

bp = unreal.load_asset("/Game/ThirdPerson/Blueprints/BP_ThirdPersonCharacter")
cdo = unreal.get_default_object(bp.generated_class())
for p in ("unarmed_light_damage", "unarmed_heavy_damage", "stick_light_damage", "stick_heavy_damage"):
    try:
        log(f"BP {p} = {cdo.get_editor_property(p)}")
    except Exception as e:
        log(f"BP {p} ERR {e}")

unreal.EditorLoadingAndSavingUtils.load_map("/Game/ThirdPerson/Lvl_ThirdPerson")
world = unreal.EditorLevelLibrary.get_editor_world()

# load the World Partition actors that matter (bonfires, fence candidates)
try:
    descs = unreal.WorldPartitionBlueprintLibrary.get_actor_descs()
    want = []
    for d in descs:
        label = str(d.get_editor_property("label"))
        cls = str(d.get_editor_property("native_class"))
        if "Bonfire" in label or "Bonfire" in cls or "Fence" in label or "Fence" in cls:
            want.append(d.get_editor_property("guid"))
    log(f"actor descs {len(descs)}, loading {len(want)}")
    if want:
        unreal.WorldPartitionBlueprintLibrary.load_actors(want)
except Exception as e:
    log(f"WP load ERR {e}")

for a in unreal.EditorLevelLibrary.get_all_level_actors():
    label = a.get_actor_label()
    cls = a.get_class().get_name()
    tags = [str(t) for t in a.tags]
    if "Bonfire" in label or "Bonfire" in cls or "Fence" in label or "Bonfire_Main" in tags or "DisableFence" in tags:
        log(f"ACTOR label={label} class={cls} tags={tags}")
log("done")
unreal.SystemLibrary.quit_editor()
