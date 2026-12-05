# Prints the player BP's potion values (CHECKPOT lines) to verify the BP keeps the C++ defaults.
import unreal

bp = unreal.load_asset("/Game/ThirdPerson/Blueprints/BP_ThirdPersonCharacter")
cdo = unreal.get_default_object(bp.generated_class())
for p in ("max_potion_charges", "potion_charges"):
    unreal.log_warning(f"CHECKPOT {p} = {cdo.get_editor_property(p)}")
unreal.SystemLibrary.quit_editor()
