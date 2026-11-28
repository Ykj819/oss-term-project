# Footstep setup (re-runnable). Headless, editor closed:
#   UnrealEditor-Cmd.exe <uproject> -ExecutePythonScript="<abs/forward/slash/path>" -unattended -nullrhi -nosplash -stdout
# 1. imports Export/Sounds/Footsteps/<Surface>/SFX_Step_*.wav -> /Game/Audio/Footsteps/<Surface>/ (character loads them)
# 2. physical materials /Game/Environment/PhysicalMaterials/PM_<Surface> (surface types named in DefaultEngine.ini:
#    1 Grass 2 Dirt 3 Stone 4 Snow 5 Leaves 6 Sand 7 Water)
# 3. landscape paint layer infos -> physical material (landscape collision uses the DOMINANT layer per spot); the map's
#    landscape actors are loaded first so they rebuild their collision materials, then saved
# 4. UAnimNotify_Footstep on the foot-contact frames (foot bone drops below 15% of its height range) of every
#    Unarmed Walk/Jog anim, track "Footsteps" (cleared first); it must rise above 40% again before the next step
#    (heel + toe contacts would otherwise give two steps)
import os
import unreal

PROJ = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
eal = unreal.EditorAssetLibrary
alib = unreal.AnimationLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
log = lambda m: unreal.log_warning("FOOTSTEP " + m)

MAP = "/Game/ThirdPerson/Lvl_ThirdPerson"
SOUNDS = ["Grass", "Dirt", "Stone", "Snow", "Leaves"]
PM_DIR = "/Game/Environment/PhysicalMaterials"
SURFACES = {"Grass": 1, "Dirt": 2, "Stone": 3, "Snow": 4, "Leaves": 5, "Sand": 6, "Water": 7}
LAYERS = {"Grass": "Grass", "Soil": "Dirt", "Stone": "Stone", "Rock": "Stone", "Sand": "Sand", "Snow": "Snow",
          "FallenLeaves": "Leaves", "Water": "Water"}
LAYER_DIR = "/Game/ThirdPerson/Lvl_ThirdPerson_sharedassets"
ANIM_DIRS = ["/Game/Characters/Mannequins/Anims/Unarmed/Walk", "/Game/Characters/Mannequins/Anims/Unarmed/Jog"]
TRACK = "Footsteps"

# ---- 1. sounds
for s in SOUNDS:
    dest = f"/Game/Audio/Footsteps/{s}"
    tasks = []
    for i in range(1, 5):
        f = os.path.join(PROJ, "Export", "Sounds", "Footsteps", s, f"SFX_Step_{s}_{i:02d}.wav")
        t = unreal.AssetImportTask()
        t.set_editor_property("filename", f); t.set_editor_property("destination_path", dest)
        t.set_editor_property("automated", True); t.set_editor_property("replace_existing", True)
        t.set_editor_property("save", True)
        tasks.append(t)
    tools.import_asset_tasks(tasks)
    ok = [eal.does_asset_exist(f"{dest}/SFX_Step_{s}_{i:02d}") for i in range(1, 5)]
    log(f"sounds {s}: {sum(ok)}/4")

# ---- 2. physical materials
pms = {}
for name, idx in SURFACES.items():
    path = f"{PM_DIR}/PM_{name}"
    pm = unreal.load_asset(path) if eal.does_asset_exist(path) else \
        tools.create_asset(f"PM_{name}", PM_DIR, unreal.PhysicalMaterial, unreal.PhysicalMaterialFactoryNew())
    pm.set_editor_property("surface_type", getattr(unreal.PhysicalSurface, f"SURFACE_TYPE{idx}"))
    eal.save_asset(path, only_if_is_dirty=False)
    pms[name] = pm
    log(f"PM_{name} surface={pm.get_editor_property('surface_type')}")

# ---- 3. landscape layers (map + landscape actors loaded so their collision picks the change up)
world = unreal.EditorLoadingAndSavingUtils.load_map(MAP)
try:
    guids = [d.get_editor_property("guid") for d in unreal.WorldPartitionBlueprintLibrary.get_actor_descs()
             if "Landscape" in str(d.get_editor_property("native_class"))]
    unreal.WorldPartitionBlueprintLibrary.load_actors(guids)
    log(f"loaded {len(guids)} landscape actors")
except Exception as e:
    log(f"(warn) loading landscape actors: {e}")
for layer, surf in LAYERS.items():
    path = f"{LAYER_DIR}/{layer}_LayerInfo"
    li = unreal.load_asset(path)
    if not li:
        log(f"(warn) missing {path}")
        continue
    li.set_editor_property("phys_material", pms[surf])
    eal.save_asset(path, only_if_is_dirty=False)
    log(f"layer {layer} -> PM_{surf}")
saved = unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)
log(f"saved dirty packages: {saved}")

# ---- 4. anim notifies
CHAIN = {"foot_l": ["root", "pelvis", "thigh_l", "calf_l", "foot_l"],
         "foot_r": ["root", "pelvis", "thigh_r", "calf_r", "foot_r"]}


def foot_heights(anim, chain, frames):
    zs = []
    for f in range(frames):
        locs = alib.get_bone_poses_for_frame(anim, chain, f, False)
        cs = unreal.Transform()
        for t in locs:
            cs = unreal.MathLibrary.compose_transforms(t, cs)
        zs.append(cs.translation.z)
    return zs


for d in ANIM_DIRS:
    for a in eal.list_assets(d, recursive=False):
        anim = unreal.load_asset(a.split(".")[0])
        if not isinstance(anim, unreal.AnimSequence):
            continue
        frames = alib.get_num_frames(anim)
        length = alib.get_sequence_length(anim)
        if alib.is_valid_anim_notify_track_name(anim, TRACK):
            alib.remove_animation_notify_events_by_track(anim, TRACK)
        else:
            alib.add_animation_notify_track(anim, TRACK, unreal.LinearColor(0.3, 0.8, 1.0, 1.0))
        report = []
        for foot, chain in CHAIN.items():
            z = foot_heights(anim, chain, frames)
            lo, hi = min(z), max(z)
            thr = lo + 0.15 * (hi - lo)                         # contact when the foot drops below this ...
            rearm = lo + 0.40 * (hi - lo)                       # ... but only after it was lifted above this
            # (heel then toe touching = two dips close together: counted once). Cyclic: start from the highest frame
            start = max(range(frames), key=lambda k: z[k])
            armed = True
            for j in range(1, frames + 1):
                k = (start + j) % frames
                if z[k] > rearm:
                    armed = True
                if not (armed and z[k] <= thr):
                    continue
                armed = False
                if True:
                    t = min(alib.get_time_at_frame(anim, k), length - 0.001)
                    n = alib.add_animation_notify_event(anim, TRACK, t, unreal.AnimNotify_Footstep)
                    n.set_editor_property("foot_bone", foot)
                    report.append(f"{foot[-1].upper()}@{t:.2f}")
        eal.save_asset(anim.get_path_name().split(".")[0], only_if_is_dirty=False)
        log(f"anim {anim.get_name()} ({length:.2f}s, {frames}f): {' '.join(sorted(report, key=lambda r: float(r[2:])))}")

# ---- 5. dive roll: body sound + surface contacts on MM_Roll_Fwd (times measured from its bone heights: shoulders /
# upper back hit 0.34 s, feet land 0.53 / 0.575 s). Re-run after re-importing the roll.
tasks = []
for i in range(1, 4):
    t = unreal.AssetImportTask()
    t.set_editor_property("filename", os.path.join(PROJ, "Export", "Sounds", "Roll", f"SFX_Roll_{i:02d}.wav"))
    t.set_editor_property("destination_path", "/Game/Audio/Roll"); t.set_editor_property("automated", True)
    t.set_editor_property("replace_existing", True); t.set_editor_property("save", True)
    tasks.append(t)
tools.import_asset_tasks(tasks)
log(f"roll sounds: {sum(eal.does_asset_exist(f'/Game/Audio/Roll/SFX_Roll_{i:02d}') for i in range(1, 4))}/3")
ROLL = "/Game/Characters/Mannequins/Anims/Unarmed/Roll/MM_Roll_Fwd"
roll = unreal.load_asset(ROLL)
RTRACK = "RollContacts"
if alib.is_valid_anim_notify_track_name(roll, RTRACK):
    alib.remove_animation_notify_events_by_track(roll, RTRACK)
else:
    alib.add_animation_notify_track(roll, RTRACK, unreal.LinearColor(1.0, 0.6, 0.2, 1.0))
for t, bone, vol in ((0.34, "spine_05", 1.2), (0.53, "foot_l", 0.8), (0.575, "foot_r", 0.8)):
    n = alib.add_animation_notify_event(roll, RTRACK, t, unreal.AnimNotify_Footstep)
    n.set_editor_property("foot_bone", bone)
    n.set_editor_property("volume_scale", vol)
    n.set_editor_property("roll_contact", True)
eal.save_asset(ROLL, only_if_is_dirty=False)
log("roll contacts added")

log("done")
if "executepythonscript" in unreal.SystemLibrary.get_command_line().lower():
    unreal.SystemLibrary.quit_editor()
