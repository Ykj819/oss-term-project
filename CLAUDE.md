# Oss_TermProject

Soulslike game, Unreal Engine 5.8 C++ (`Source/Oss_TermProject`). The user is Korean and new to the UE editor:
answer in Korean and give exact editor paths / clicks for anything they must do in the editor.

## Build
- `E:\Epic Games\UE_5.8\Engine\Build\BatchFiles\Build.bat Oss_TermProjectEditor Win64 Development -Project=<this folder>\Oss_TermProject.uproject -WaitMutex`
- The build fails while the editor is open (Live Coding). If a change touches a header or adds a class,
  say at the start of the reply that the editor must be closed. .cpp-only changes can use Ctrl+Alt+F11 in the editor.

## Creating assets without the editor (materials etc.)
- PythonScriptPlugin + EditorScriptingUtilities are enabled. With the editor closed:
  `E:\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe <uproject> -run=pythonscript -script="<file.py>" -unattended -nosplash -stdout`
  Scripts live in `Tools/` (example: `Tools/create_weather_material.py`). Print a marker with `unreal.log_warning` and grep for it.
- Engine debug materials (`/Engine/EngineDebugMaterials/*`, e.g. M_SimpleTranslucent) are NOT flagged for instanced static
  meshes and are read-only: on an ISM, UE silently draws the grey default material. Use a project material with
  `used_with_instanced_static_meshes = True` (e.g. `/Game/Effects/M_WeatherParticle`: unlit translucent, param "Color").
- In the commandlet, `unreal.get_editor_subsystem(...)` returns None; use `EditorAssetLibrary` / `EditorStaticMeshLibrary`
  / asset properties. Static mesh import example: `Tools/import_stylized_tree.py` (AssetImportTask, UCX_ collision).
- No collision on a mesh from the commandlet: `EditorStaticMeshLibrary.remove_collisions` silently does nothing;
  set `body_setup.agg_geom = unreal.KAggregateGeom()` and the default instance profile to NoCollision
  (`Tools/foliage_no_collision.py`). Custom collision = `UCX_<mesh>_00` objects exported in the same FBX.
- Environment asset generators (Blender, re-runnable): `Export/Blender/scripts/trees/*` (stylized/bare/autumn/realistic
  trees), `scripts/props/*` (rocks, grass, flowers; shared `props_common.py`), `scripts/textures/*` (bark + 8 stylized
  surface textures). UE import: `Tools/import_stylized_tree.py`, `import_stylized_batch.py`, `import_realistic_tree.py`.
  Landscape material `M_Stylized_Landscape` (7 height-blended paint layers, shared wrap samplers):
  `Tools/create_landscape_material.py`. Material shader stats read 0 in the commandlet (shaders not compiled there).
  Also: `Tools/import_grass_tuft.py`, `reimport_stylized_textures.py`, `create_foliage_types.py` (<Mesh>_FoliageType),
  `import_stylized_props.py` (fence etc.), `import_clouds.py` (clouds from `scripts/props/gen_clouds.py`, saved in
  `Export/Blender/StylizedClouds.blend`). UE 5.8 landscape: paint layers appear only after Paint tab ->
  "Create Layers From Assigned Materials" + "Auto-Fill Target Layer Assets".
- Stone arch passage (2026-11-22): `Export/Blender/scripts/props/gen_stone_tunnel.py` (headless, `--factory-startup`;
  saves `Export/Blender/StoneTunnel.blend`) -> `SM_StoneTunnel` (4 m tileable segment along +X, pivot = floor centre at
  x=0, inside 5 m wide / 3.7 m high) + `SM_StoneTunnel_Entrance` (segment + arch ring/pillars at x=0), UCX convex pieces.
  Import `Tools/import_stone_tunnel.py` -> `/Game/Environment/Props` (deletes + re-imports; reimport in the editor once
  placed). Import pitfalls: pass `-script=` as an ABSOLUTE forward-slash path (relative resolves against the engine
  Binaries dir); passing an `FbxImportUI` as task options made Interchange drop the UCX collision, and a later
  re-import keeps those stored settings (delete the asset first).
  Vertical round shaft variant (no entrance): `scripts/props/gen_stone_shaft.py` -> `SM_StoneShaft` (4 m segment, stacks
  along +Z, pivot = centre at the bottom, inner radius 2.5 m, wall 0.45 m, 24 UCX wedges; `StoneShaft.blend`),
  import `Tools/import_stone_shaft.py`.
- Material compile errors are invisible in the commandlet (no shaders compiled) and UE then draws the grey grid default
  material. Check new materials by loading them in `-ExecutePythonScript ... -RenderOffscreen` and grepping the log for
  "Failed to compile" + the "(Node ...)" lines. VertexColor alpha: connect the node's "A" output (a ComponentMask on its
  default output is float3 -> compile error).
- Bonfire (2026-11-22): `scripts/props/gen_bonfire.py` (headless; `Bonfire.blend`) -> `SM_Bonfire` (stone ring, ash,
  log teepee; vertex colours, M_Stylized_Prop, 1 UCX, Nanite) + `SM_BonfireFlame` (7 lathed flame tongues; vertex colour
  RGB = colour, A = sway weight; Nanite off). Import `Tools/import_bonfire.py` (commandlet) also creates
  `/Game/Environment/Materials/M_BonfireFlame` (unlit additive, two upward-panned `T_FlameNoise` samples on the flame's
  cylindrical UVs erode the tips; params Glow / Erode / FlickerSpeed / Sway; deleted + rebuilt each run, flame mesh is
  deleted first; texture from the generator -> `/Game/Environment/Textures`). `ABonfire` uses both
  meshes; `SetFireIntensity` drives light + flame Glow together.
- Enemy redesign (2026-11-23): plush enemies on SK_Mannequin. `scripts/characters/gen_plush_enemies.py` (headless
  `--factory-startup`: imports `Export/Reference/SKM_Manny_Simple.fbx` WITH leaf bones - PlayerKnight.blend's rig has no
  head/ball_*, Club.blend's rest pose is an anim pose, don't build meshes on it) -> metaball bodies along the bones,
  decimated, bone-heat weights on the main bones, black eye spheres -> `SKM_PlushBear` (1500 tris: EnemyCharacter,
  EnemyRanged tint 1.35, EnemyShield tint 0.5) / `SKM_PlushBunny` (2000 tris, EnemyClub). Colours are vertex colours;
  `M_PlushEnemy` param "Paint Tint" (= BodyTint) multiplies them. `scripts/props/gen_enemy_props.py` -> `SM_ClubBat`
  (origin = grip), `SM_EnemyShield` (iron, real size, back grips), `SM_FogTree` (metaball tree, realistic bark UVs),
  T_BatWood / T_FogNoise. `scripts/mannequin/build_shield_anims.py` (Club.blend, gen_fishman_v2 `make`) ->
  MM_Shield_Hold/Brace/Push (UpperBody slot) and prints the shield X/Z that match the hands (EnemyShield ShieldForward /
  ShieldLift). All imported by `Tools/import_enemy_designs.py` (-ExecutePythonScript -nullrhi) into
  /Game/Characters/Enemies/{Meshes,Materials,Textures} + /Game/Characters/Mannequins/Anims/Shield; fog = `M_EnemyFog`
  (lit translucent, world noise, soft edges, depth + camera fade). No CameraDepthFade node in Python: use PixelDepth.
- Lock-on marker = on-screen UMG `ULockOnWidget` (LockOnWidget.h/.cpp; builds its Image in code when the Designer is
  empty), BP child `/Game/UI/WBP_LockOn` + `T_LockOnRing` (pink tint) from `Tools/create_lockon_widget.py`. The player
  projects GetLockOnPoint to the screen each tick; the old 3D sphere `LockOnMarker` stays hidden.
- Death = `ADeathSmoke::Poof(actor)` (DeathSmoke.h/.cpp): hides the actor at once (meshes' physics/collision off) and
  spawns camera-facing smoke cards sized from the visible mesh bounds (skips HealthBar*/LockOn*/FogPuff*/ISM). Called
  by EnemyCharacter::HandleDeath (all enemies; ResetEnemy un-hides), the 3 bosses and the player (Respawn un-hides).
  Flipbook v2: `scripts/props/gen_death_smoke_sim.py` (Mantaflow burst: growing emitter + cloud-textured inflow +
  turbulence, ~14 min headless, 8x8 of 256 px; its Mantaflow cache `Export/Blender/cache_death_smoke` is temporary,
  ~6.5 GB, deleted at the end of each run unless `-- --keep-cache`; v1 noise puff `gen_death_smoke.py` is 4x4) -> `Tools/import_death_smoke.py` (GRID) ->
  /Game/Effects/DeathSmoke/M_DeathSmoke (custom data 0 = frame, 1 = opacity; params Tint, EmissiveBoost, OpacityScale).
- FireGirl (2026-11-23, static sitting butler girl + stool): live-edited `Export/Blender/firegirl_maybe.blend` (UE-mannequin
  armature `root` posed sitting, Rigify `rig` hidden). Posed objects frozen to `BK_*` copies (collection `FireGirl_Bake`,
  subsurf -1 level), one Smart-UV atlas `BakeUV`, Cycles DIFFUSE colour bake -> `Export/Textures/FireGirl/T_FireGirl_BC.png`
  (apply non-uniform object scale first: the blindfold `평면` had scale 0.01/0.09/1.15 and ate the atlas), joined + scaled
  1.70/12.05 -> `Export/SM_FireGirl.fbx` / `SM_FireGirl_Stool.fbx` (shared pivot). UE: `Tools/import_firegirl.py` ->
  /Game/Characters/FireGirl (M_FireGirl two-sided, Nanite). Used by the level-up NPC `AFireGirl` (FireGirl.h/.cpp:
  static `Body` + `Stool` components, yaw -90, offset (-20, 0, -96); the old Quinn skeletal mesh + idle anim are gone).
- Bonfire travel: resting at any bonfire other than the one labelled / tagged `Bonfire_Main` shows a Slate panel
  (character `ShowTravelMenu`) with "Travel to Bonfire_Main": camera fade, teleport to its GetRespawnTransform, stay
  kneeling, it becomes LastBonfire. Main bonfire registers itself with the player in BeginPlay (location remembered
  while streamed out). Label lookup is editor-only: packaged builds need the actor tag.
- Boss fog gate `AFogGate` (FogGate.h/.cpp): origin = bottom centre, Width/Height/Thickness, blue arrow (+X) = the only
  direction the player can walk through (player capsule `IgnoreActorWhenMoving` while at the wall coming from -X; enemies
  always blocked). Optional `Boss` (Fishman/Wolf/Tree) -> fades out (param Fade) and stops blocking when it is defeated.
  3 engine planes with `/Game/Effects/FogGate/M_FogGate` (`Tools/create_fog_gate_material.py`; the commandlet crashes
  on exit AFTER saving - harmless).
- Save game `USoulsSaveGame` (slot "SoulsSave"): written ONLY in StartResting (`SaveAtBonfire`): souls, Vigor/Endurance/
  Strength, bonfire actor name + respawn transform, defeated bosses, Bonfire_Main transform. Character BeginPlay
  `LoadFromSave` teleports to the saved bonfire with movement disabled until that bonfire has streamed in (<= 10 s).
  `UBossProgressSubsystem::Initialize` (game/PIE worlds only) loads the defeated bosses; bosses Destroy() in BeginPlay if
  defeated; fence opens instantly and is re-opened whenever WP reloads it. Console `DeleteSave` = new game next start.
  Not saved: dropped souls, the stick toggle, normal enemies. A successful save shows a small fading "Save.." text
  top right (`ShowSaveIndicator`, file-static in Oss_TermProjectCharacter.cpp).
  Title screen (Slate `TitleScreenWidget`, shown by the character the tick after BeginPlay, game paused, UI-only
  input; 2026-12-06): black background, the user's hand-painted images (screenshots cleaned to RGBA by
  `Export/Blender/scripts/textures/prep_title_images.py` -> `Export/Textures/Title/` -> `Tools/import_title_images.py` ->
  /Game/UI/Title, always cooked, loaded by path): logo + NEW GAME (deletes the save + OpenLevel of the current level,
  static GSkipTitleOnce skips the title once) / CONTINUE (needs a save; already applied, just closes) / SETTING
  (`SPauseMenu` with SettingsOnly) / QUIT GAME; "Ver: 1.0.0" top right, credit "SEOULTECH 23101197 <name>" bottom right
  (Hangul as \u escapes in the source).
- Boss progress: `UBossProgressSubsystem` (world subsystem, session only, no save game). Fishman/Wolf/Tree HandleDeath call
  NotifyBossDefeated; at 3 the level StaticMeshActor labelled / tagged `DisableFence` (SM_StylizedFence in Lvl_ThirdPerson)
  is made Movable and slerps pitch +90 over 2 s (label lookup is editor-only: packaged builds need the actor tag),
  and every AFireGirl Vanish()es (DeathSmoke poof; one streamed in later destroys itself in BeginPlay). From then on
  resting at the main bonfire shows a LEVEL UP button in the rest menu (`ShowTravelMenu` builds Travel and/or LevelUp;
  closing the level-up menu while resting saves and re-shows it; E closes the level-up menu before standing up).
- Tree boss leaf storm: `scripts/props/gen_storm_leaves.py` -> `Tools/import_storm_leaves.py` (M_StormLeaf, atlas cell =
  custom data 0). Root spike + warning disc: `Tools/create_root_spike_material.py` (M_RootSpike, Glow param).
- Placed actors keep saved values of UPROPERTY component arrays: after replacing subobjects (e.g. EnemyClub ClubParts,
  EnemyFogTree TreeParts) rebuild such arrays in BeginPlay or the old entries load as null and crash.
- Camera occlusion fade: `MPC_CameraOcclusion` (CameraPos/PlayerPos written each tick by `UpdateCameraOcclusion` in
  Oss_TermProjectCharacter.cpp) + masked dither nodes added to tree/prop materials by `Tools/create_camera_occlusion.py`
  (skips materials already tagged; new environment materials must be added to its TARGETS list).
- Placing actors in a map: a `-run=pythonscript` commandlet cannot spawn (EditorLevelLibrary.spawn_* returns None).
  Run the headless editor instead: `UnrealEditor-Cmd.exe <uproject> -ExecutePythonScript="<file>" -unattended
  -nullrhi -nosplash -stdout`, load the map, spawn, `EditorLoadingAndSavingUtils.save_dirty_packages`, then
  `SystemLibrary.quit_editor()` (example: `Tools/place_clouds.py`; main map `/Game/ThirdPerson/Lvl_ThirdPerson`, World
  Partition — far actors need `is_spatially_loaded = False`).
- New materials for Nanite meshes (all env meshes import with Nanite on): set `used_with_nanite = True` when creating
  them (`Tools/fix_nanite_material_usage.py` fixes existing ones).
- Player model `SKM_PlayerKnight` (/Game/Characters/PlayerKnight, skeleton SK_Mannequin, PA_Mannequin, on
  BP_ThirdPersonCharacter; previous mesh was SKM_Quinn_Simple, BP backup in Saved/). Built in
  `Export/Blender/PlayerKnight.blend` by `scripts/characters/gen_player_knight.py` on the exact mannequin reference
  pose from `Export/Reference/SKM_Manny_Simple.fbx` (`Tools/export_manny_reference.py`; skeletal FBX export needs the
  headless editor WITH rendering: `-ExecutePythonScript ... -RenderOffscreen`, it asserts under -nullrhi and crashes
  in the commandlet). Vertex colour A = metallic. Import: `Tools/import_player_knight.py` (Interchange).
  New characters on the mannequin: same method (rigid {bone: w} pieces for plates, weights copied from the mannequin
  mesh for bending parts; pad tubes must follow the bones through the joints).
- Python struct arrays (e.g. `skeletal_mesh.materials`): indexing returns a COPY — edit the copies, collect them in a
  new list and `set_editor_property` the whole list (editing `mats[i]` in place silently does nothing).
- Player knight v2 (~50k tris): `scripts/characters/gen_player_knight_v2.py` (reuses v1's Kit/make_object) +
  `bake_player_knight.py` (Smart UV, Cycles bake of vertex colours + AO -> `Export/Textures/PlayerKnight/T_PlayerKnight_
  {BC,ORM}.png`), material `M_PlayerKnight`; `Tools/assign_player_knight_material.py` re-applies it.
- Player knight v4 (current, ~190k tris, no decimation, 4K bake: set `RES = 4096` in the bake module's globals):
  `gen_player_knight_v4.py`, built from measurements of the user's turnaround concept
  (`C:\Users\ykj08\Desktop\이미지\a7e3d496-...webp`). Check shape changes with `scripts/characters/compare_ref.py`
  (renders ortho front/side/back at the image's scale next to the concept -> `Export/Blender/compare/compare.png`).
  v3 (`gen_player_knight_v3.py`) is superseded. `make_parts.py` splits the baked v4 mesh into 24 named parts
  (labels from `Kit4.part()` calls in v4) -> `Export/Blender/PlayerKnight_Parts.blend` (user's assembly practice file;
  not part of the UE pipeline). v2 backups: `PlayerKnight_v2_backup.blend`,
  `Export/SKM_PlayerKnight_v2_backup.fbx`, `Export/Textures/PlayerKnight_v2_backup/`.
- Pass `-script=` with FORWARD slashes: a backslash path like `Tools\reimport_...` breaks (`\r` is read as an escape).
- Blender pitfall: objects removed in the same script stay as `None` in `view_layer.objects` until
  `view_layer.update()`.
- Blender procedural colours don't survive FBX: bake them to vertex colours, export `colors_type='SRGB'`. UE passes the
  FBX's sRGB values straight to the material's VertexColor (FbxMesh.cpp decodes, the mesh build re-encodes), so the
  material raises them to the power 2.2. In bmesh, write `color_srgb`-encoded values into byte colour layers.
- Unlit / emissive colours: the project uses physical auto exposure (ExtendDefaultLuminanceRange), so an emissive 1.0
  looks dark grey. Scale by the level's sun: white surface ~ sun lux / pi (see BossWeatherComponent).

- Player forward walk/jog are Epic's MALE Manny anims (MM_Walk_Fwd / MM_Run_Fwd from the engine plugin MoverExamples)
  imported OVER `MF_Unarmed_Walk_Fwd` / `MF_Unarmed_Jog_Fwd` (root-locked, RateScale 1.27 / 1.15 to match the blend
  space's 300 / 600 cm/s) by `Tools/import_manny_locomotion.py` (needs `'-EnablePlugins=Mover,ChaosMover,CableComponent,
  MoverExamples'` quoted in PowerShell, `-RenderOffscreen`; the editor crashes on exit afterwards, the assets are already
  saved). Originals: `Saved/Backup_FemaleLocomotion/`. Strafe/backward walk anims are still the female ones.
- Grayscale textures (TC_GRAYSCALE, srgb False) need sampler type SAMPLERTYPE_LINEAR_GRAYSCALE; plain GRAYSCALE = compile
  error -> grey default material.
- User's Tripo knight (2026-11-24): `Tools/import_hq_knight.py` -> /Game/Characters/HighQualityKnight/SKM_HQKnight on
  its own skeleton (UE5 mannequin bone names but Blender bone axes, T-pose, ~97 cm; unusable with player anims), source
  in `Export/HighQualityKnight/`. Fitted onto the mannequin by `Export/Blender/scripts/characters/fit_hq_knight.py`
  (scale to Manny's pelvis height, per-bone affine maps of limbs/fingers onto Manny's joints, torso kept; the copied
  mesh already holds the vertex-group names - Blender 3+ stores them on the mesh data) -> `Export/SKM_HQKnight_Manny.fbx`
  -> `Tools/import_hq_knight_manny.py` -> SKM_HQKnight_Manny (SK_Mannequin, PA_Mannequin, M_HQKnight).
  Runtime swap: `AModelSwapVolume` (ModelSwapVolume.h/.cpp, box trigger, NewMesh default = SKM_HQKnight_Manny) ->
  `ChangeBodyMesh` (ADeathSmoke::Burst = smoke without hiding, mesh changes BodySwapDelay later, stick/potion re-gripped
  by UpdateHandAttachments). One way; kept through death; saved at bonfires (USoulsSaveGame::BodyMesh).
- Last boss mesh (2026-11-27): user's Tripo model (painter woman in a long dress, A-pose, no rig), user-edited in
  `Export/Blender/LastBoss.blend` (original `Desktop\이미지\lastboss.fbx`). `scripts/characters/fit_last_boss.py`: scaled to
  Manny's height, forearms turned onto Manny's hands, weights copied from the Manny mesh (Data Transfer), whole skirt
  reweighted pelvis + thighs (thigh share 0.15 -> 0.65 at the knees; boots keep foot weights) -> `LastBoss_Fit.blend`,
  `Export/SKM_LastBoss.fbx` -> `Tools/import_last_boss.py` -> /Game/Characters/LastBoss/SKM_LastBoss on SK_Mannequin
  (M_LastBoss = base colour only; no physics asset, not used anywhere yet). Libraries.load'ed objects: use matrix_basis
  (matrix_world is not evaluated yet).
- Last boss fight (2026-11-29, temporary plain-weapon set): `ALastBoss` (LastBoss.h/.cpp, SKM_LastBoss x1.2, ABP_Unarmed
  walk, no melee) casts ONE anim `MM_LastBoss_Summon` (right hand thrown forward, fingers spread; weapons appear at
  SummonFraction 0.44 = frame 50/112) and spawns `ASummonedWeapon`s (SummonedWeapon.h/.cpp: SwordSweep fan, SwordRain
  5/7, SpearThrust, AxeChop, 3/5 Arrows; swept segment-vs-capsule hits, one hit per weapon, causer = the weapon;
  ground marker = engine Plane + M_SummonWarning, sword rain only; every other move runs at FastMoveSpeed 1.2). Save/progress id "LastBoss"; NOT a fence boss
  (AreAllBossesDefeated checks the 3 ids). Anim: `scripts/mannequin/gen_lastboss_summon.py` (on gen_fishman_v2: keeps
  hand twist + spread_twist, analytic finger posing `pose_fingers` with tips measured from the mesh) built by
  `build_lastboss_summon.py` on Club.blend (display mesh SKM_LastBoss from LastBoss_Fit.blend, previews
  compare/lastboss_summon.png + lastboss_hand.png, saves LastBoss_Anims.blend). Weapons:
  `scripts/props/gen_summon_weapons.py` (+Z = tip, X = edge). UE: `Tools/import_summon_weapons.py` (meshes, M_SummonWeapon
  masked dither Fade + Glow rim, M_SummonWarning, the anim) -> /Game/Characters/LastBoss/{Weapons,Anims}.
  Python material pitfall: ComponentMask / Length nodes left a float2 there (compile error); dot with (1,0) / sqrt(dot).
- Player weapon (2026-11-24): wooden sword `SM_WoodSword` (`Export/Blender/scripts/props/gen_wood_sword.py`: subdivided
  cage parts, vertex colours, 95 cm, +Z up the blade, origin = centre of the length, X = edge; handle 5.5-37.5 cm from
  the bottom because the stick anims grip 30 cm + 17 cm from the end) -> `Tools/import_wood_sword.py` ->
  /Game/Characters/PlayerKnight/Weapon (M_WoodSword: VertexColor^2.2, no occlusion dither, Nanite off, no collision).
  Character `WeaponMesh` (default SM_WoodSword, empty = old cylinder) goes on StickMesh at real size; its length
  replaces StickLength (grip + hit capsule); edge faces wrist->knuckles, `WeaponRoll` turns it.
  Iron sword `SM_IronSword` (2026-11-26): `gen_iron_sword.py` = the wood sword's exact layout/length (bounds identical),
  steel blade, vertex colour A = metallic -> `Tools/import_iron_sword.py` (M_IronSword). `AModelSwapVolume::NewWeapon`
  (default SM_IronSword) swaps it in with the body: `ChangeBodyMesh(Body, bSmoke, Weapon)`, saved as
  `USoulsSaveGame::WeaponMesh`.
- Sounds (2026-11-27): procedural footsteps `Export/Sounds/gen_footsteps.py` (numpy only; run with Blender's
  `5.2\python\bin\python.exe -I`; no system numpy) -> `Export/Sounds/Footsteps/<Grass|Dirt|Stone|Snow|Leaves>/
  SFX_Step_*_0N.wav` + `_Preview_*.wav`. Claude can't hear: check every sound with `Export/Sounds/spectrogram.py`
  (PNG sheet, log freq, shared dB) and look at it. Pitched sine thumps read as wood knocks / 'boing' (curved low chirps
  in the sheet): use low-passed noise for weight.
  In UE: `Tools/setup_footsteps.py` (headless, re-runnable) imports them to /Game/Audio/Footsteps/<Surface>, makes
  /Game/Environment/PhysicalMaterials/PM_* (surface types in DefaultEngine.ini: 1 Grass 2 Dirt 3 Stone 4 Snow 5 Leaves
  6 Sand 7 Water), sets each landscape LayerInfo's phys material (Soil->Dirt, Rock->Stone, FallenLeaves->Leaves; dominant
  layer wins, landscape actors loaded first so collision updates) and puts `UAnimNotify_Footstep` (track "Footsteps",
  foot-z dips with hysteresis) on all Unarmed Walk/Jog anims. `AOss_TermProjectCharacter::PlayFootstep` traces under
  the foot; Sand/Water use dirt sounds, no phys material = stone. Console `Footstep.Debug 1`. Player only.
  Roll: `Export/Sounds/gen_roll_sound.py` (imports Step from gen_footsteps; timed to MM_Roll_Fwd: hands 0.27, back
  0.34, feet 0.53/0.575 s) -> /Game/Audio/Roll/SFX_Roll_0N, played attached in DoRoll (`RollSounds`); setup_footsteps.py
  also adds bRollContact footstep notifies (track "RollContacts") to MM_Roll_Fwd -> re-run it after re-importing the roll.
- Combat sounds (2026-11-30): `Export/Sounds/gen_combat_sounds.py` (reuses gen_footsteps' Step; `whoosh()` = STFT
  band-sweep noise; optional args = only those names) -> `Export/Sounds/Combat/<Name>/SFX_<Name>_0N.wav` ->
  `Tools/import_combat_sounds.py` (headless -ExecutePythonScript) -> /Game/Audio/Combat/<Name> (always cooked,
  DefaultGame.ini). `UCombatAudioSubsystem::Play / PlayAttached` (CombatAudio.h/.cpp, folder name = `ECombatSound`,
  variants found by path at start, shared 3D attenuation 4 m -> 40 m). `UMeleeHitComponent` SwingSound (window opens) /
  HitSound (only when ApplyDamage > 0). Player: ScheduleHitWindow picks swing/hit by weapon (`IsMetalWeapon` = mesh name
  contains "Iron") + heavy; TakeDamage plays Block*/PerfectBlock/GuardBreak/PlayerHurt; `CombatSoundVolume`. Enemies:
  `SetSwingSound` in constructors (Club, Shield, Wolf) / StartAttack; EnemyShield block -> ShieldBlock; rock throw /
  RockImpact; `ADeathSmoke::Burst(Target, bSound)` -> DeathPoof (pitch/volume from body size; model swap smoke too).
  Boss sounds: `Export/Sounds/gen_boss_sounds.py` (same output folder/enum; `voice()` = formant-filtered pulse train for
  roars/growls, `creaks()`, seamless loops StormWind + placeholder BossMusic, which the import script marks looping).
  `UBossAudioComponent` (BossAudioComponent.h/.cpp) on Fishman/Wolf/Tree/LastBoss: StartFight in Engage (music fade-in
  + Voice), EndFight(true) in HandleDeath (BossVictory 2D), EndFight(false) in ResetBoss and when the player dies,
  PlayVoice at phase 2 / tree roar, distance-based StepSound, SetLoop (tree storm wind = StormWeight). Boss impacts =
  MeleeHit SwingSound set per action in each boss ScheduleHitWindow (plays when the window opens). RootSpike: rumble in
  BeginPlay (pitched to WarnTime) + burst; SummonedWeapon: cues via `Crossed()` on the move clock; FogGate: FogPass.
  Fishman phase-2 rain: `RainLoop` (loop) played 2D by `UBossWeatherComponent::UpdateRainSound` (Weather == Rain,
  volume = Weight * RainVolume). New ECombatSound values go at the END of the enum (before Count).
  World/system sounds: `Export/Sounds/gen_world_sounds.py` (BonfireLoop 3D loop via `SpawnLoopAttached` in
  ABonfire::BeginPlay, BonfireRest, PotionSlosh (drink start), SoulGain (AddSouls, bPlaySound) / SoulRetrieve
  (SoulDrop), LevelUp, MenuOpen/Close (level-up menu), MenuConfirm (title Continue), YouDied (HandleDeath),
  TravelWhoosh). PotionDrink (heal) and FenceFall were removed at the user's request (2026-12-01; assets still exist).
  Ambience (2026-12-01): `Export/Sounds/gen_ambience_sounds.py` (AmbForest, AmbCave, SnowWind, TitleMusic loops).
  `UAmbienceComponent` on the player (AmbienceComponent.h/.cpp): outdoor <-> cave crossfade when traces from the head
  hit a static mesh named *StoneTunnel* / *StoneShaft* (ceiling, or >= 4 of 6 walls for the shaft), transient
  UReverbEffect via ActivateReverbEffect (only sounds with an attenuation = reverb send: combat sounds + footsteps now
  use UCombatAudioSubsystem::GetAttenuation), ducks while UBossAudioComponent::IsAnyFightActive. No field music (user).
  Title music = UI-sound loop (plays while paused), fades out in CloseTitleScreen. Landing: `Landed` -> two surface
  steps (PlayFootstep bLanding skips the on-ground check; Landed runs while still Falling) + HeavyStep on big drops.
  Enemy footsteps: UAnimNotify_Footstep -> AEnemyCharacter::PlayFootstep -> `EnemyStep` (soft thump only: the user
  did not want the grit / rattle of the player's surface sets; `PlayCharacterFootstep` is kept but unused);
  EnemyWolf uses a UBossAudioComponent for distance steps only (EnemyStep). Birds in AmbForest halved (user). Wolf blizzard: BossWeatherComponent SnowWind (SnowWindVolume).
  fft_filter in gen_boss_sounds keeps f[0] ~ 0 (1 Hz there killed low-passed control curves).
- Hit effects (2026-12-02): `AHitEffect::Spawn(ctx, EHitFX, At, Dir, Scale, Victim)` (HitEffect.h/.cpp: camera-facing
  cards on 2 ISMs like DeathSmoke; Victim flashes via overlay material M_HitFlash; AEnemyCharacter victims spill
  fluff + cloth). Also SpawnSurfaceDust (PlayFootstep: roll contacts / landing / steps above RunDustMinSpeed, style per
  surface type), SpawnGroundImpact (Fishman slam/jump/stomp when the hit window opens + ShakeNear), SpawnHeal
  (ApplyPotionHeal), SpawnLevelUp, SpawnBonfireEmbers (Bonfire rest). Boss phase-2 burst was removed at the user's request.
  `UMotionTrailComponent` (MotionTrailComponent.h/.cpp): swept ribbon, Strands > 0 = thin parallel lines (wolf ClawTrail
  on paw_r/paw_l during claw windows). `UCombatFXComponent` on the player (CombatFXComponent.h/.cpp): weapon trail (a
  UMotionTrailComponent; module ProceduralMeshComponent), hit stop (global time
  dilation, real-time restore), camera shake (FollowCamera relative rotation), red vignette (Slate SImage). Fed by
  `UMeleeHitComponent::OnDamageDealt` (native, carries Taken + impact) and the character's TakeDamage / ScheduleHitWindow.
  Textures `Export/Blender/scripts/textures/gen_hit_fx.py` (numpy, Blender's python -I; atlas preview
  `Export/Blender/compare/hit_fx_atlas.png`; 4x3 cells, row 3 = paint splat/droplet/daub/teardrop, ROWS in the import
  script) -> `Tools/import_hit_effects.py` (commandlet) -> /Game/Effects/Hit.
  Last boss paint FX (multicolour palette `HitFX::Paints`, FEmit bPalette / InwardRadius / bBuildUp): SpawnPaintGather
  (hand_r during the cast, ALastBoss::GatherFX) -> SpawnPaintBurst (SummonWeapons), SpawnPaintAura every 0.3 s while
  bPhaseTwo, SpawnPaintDissolve on death (replaces DeathSmoke::Poof; actor hidden by hand). ASummonedWeapon: SpawnPaintForm
  on appear (replaced the smoke), SpawnPaintDrip when vanishing, `Trail` (UMotionTrailComponent, random paint colour,
  arrows white) via SetTrail while striking, SpawnPaintImpact (rain / axe), SpawnPaintSplash (arrow sticks).
- Music (2026-12-03): the user's tracks `Export/Sounds/Music/Start theme.m4a` (title) and `Danza de las.m4a` (last
  boss) -> ffmpeg (48 kHz mono 16-bit, edge fades) -> `Export/Sounds/Combat/{TitleMusic,LastBossMusic}/SFX_*_01.wav` ->
  `Tools/import_music.py` (only these two, looping). ECombatSound::LastBossMusic = ALastBoss's BossAudio->Music; other
  bosses keep the placeholder BossMusic. gen_ambience_sounds.py no longer writes TitleMusic (placeholder backup in
  Export/Sounds/Music). Boss victory jingle removed from UBossAudioComponent::EndFight (user).
- HUD (2026-12-05, Slate, no assets): NO `AddOnScreenDebugMessage` anywhere in gameplay code (user: no debug text; use
  UE_LOG). `HUDBanner::ShowDeath / ShowBossFelled / Show` (HUDBanner.h/.cpp: full-width dark band + spaced letters, fade +
  slow zoom on real time, viewport z 50; player HandleDeath, the 4 bosses' HandleDeath). `PlayerStatsOverlay::Create`:
  health bar with a delayed yellow trail (hold 0.7 s, then drains), stamina, potion slot bottom-left (bottle drawn from
  FSlateRoundedBoxBrush in PotionColor + count, grey at 0), souls bottom-right, interaction prompt bottom-centre
  ("[E] " + UInteractionComponent::GetFocusedPrompt, hidden when empty), above it a pulsing red "!! [E] !!" while any
  AEnemyLeech IsAttachedToPlayer (character's overlay lambda; leech ShowHint is empty). Damage trails (player health +
  BossHealthBar) share `FDelayedBarValue` (DelayedBarValue.h).
- Hand-drawn UI (2026-12-06, user's paintings, all UI is to be hand-drawn): screenshots in `Desktop\이미지` ->
  `Export/Blender/scripts/textures/prep_hand_ui.py` (IMAGES table name -> file [+ crop]; alpha from brightness, colour
  un-multiplied from black, stray blobs dropped) -> `Export/Textures/UI/HandDrawn/T_HD_*.png` -> `Tools/import_hand_ui.py`
  -> /Game/UI/HandDrawn (always cooked). `HandDrawnUI` (HandDrawnUI.h/.cpp): Brush/Size (T_HD_<Name>, else
  T_Title_<Name>; size = GetImportedSize, the editor reports placeholder sizes while compiling), Image (by height),
  Number (glyphs D0-9 . % + x /), BarFill (UV-cut paint bar), Button (hover anim), PromptImage / BossNameImage (text ->
  image). Used by PlayerStatsOverlay (bars, Potion/PotionEmpty, KeyR, Soul + digits, KeyE + Rest/StandUp/Talk/Interact,
  Bang alert), BossHealthBar (Boss* names), HUDBanner (YouDied / EnemyFelled), SPauseMenu (Logo header, buttons,
  labels, SliderBar/SliderHandle, BACK), title, lock-on (T_HD_LockOn), LevelUpMenuWidget, bonfire travel menu,
  `EnemyHealthBars` (screen-space paint bars for AEnemyCharacter::GetHealthBarInfo, projected size, hidden behind
  walls / > 40 m; the 3D cube bars stay hidden). New drawing: add it to IMAGES in prep_hand_ui.py, run it with the
  names as args, then import_hand_ui.py.
- Ending (2026-12-06): ALastBoss::HandleDeath shows "PainterSlayed"; PortalDelay (5 s) later spawns
  `ARealWorldPortal` (RealWorldPortal.h/.cpp: query-only sphere + paint bursts, no light (user), prompt "Back to real world" ->
  BackToRealWorld image) -> E: "Congratulation" banner, player input off, ReturnDelay (5 s) -> ReturnToTitle.
  `HUDBanner::ShowImage` = any hand-drawn image banner.
  Last boss back leap: state Leap; Decide() with the player < LeapTriggerRange rolls LeapChance (cooldown) -> TryLeap
  searches a direction away from the player (ground trace + capsule sweep) and LaunchCharacter's a ballistic arc
  (LeapDistance / LeapTime); lands -> paint burst + EnterRecover. Title NEW GAME with a save asks "Your save will be
  deleted" YES / NO in plain text (user: text is fine there).
- Pause menu `SPauseMenu` (PauseMenuWidget.h/.cpp): Esc + P (runtime IA_Pause; Esc ends PIE) -> character
  TogglePauseMenu (blocked over title / level-up / travel / resting / dead), CONTINUE / SETTING / TO TITLE (reload level ->
  title, play resumes from the bonfire save) / QUIT GAME. SETTING = `GameOptions` (GameOptions.h/.cpp, GameUserSettings.ini
  [OssOptions]): UI scale (default 1.4 (user), ini Version 2 drops older saved scales; = UUserInterfaceSettings::ApplicationScale, scales ALL viewport UI; applied in
  character BeginPlay), master volume (SetTransientPrimaryVolume), mouse sensitivity (DoLook).
- Packaging (2026-12-06): assets the C++ loads by path / TSoftObjectPtr default (attack/roll anims, sounds, effects)
  were missing in the first packaged build (no cooked package references them when the BP keeps the C++ default).
  DefaultGame.ini DirectoriesToAlwaysCook now covers /Game/Characters, Audio, Effects, UI, Environment/{Materials,Props};
  a new folder loaded from code must be added there.
  Second packaged bug: attacks / rolls stopped after a few minutes = the GC unloaded anims held only by
  TSoftObjectPtr. Every `LoadSynchronous()` is wrapped in `KeepLoaded(...)` (KeepLoaded.h: AddToRoot outside the
  editor); do the same for new soft loads (or hold the result in a UPROPERTY).
- Headless UE runs: redirect stdout to a file and grep it; piping into `Select-Object -First N` kills the editor
  mid-save.

## Mannequin animations made in Blender — required method
Every procedural mannequin animation (player stick, club giant, anything two-handed or with fast arm motion) is
generated with the pipeline in `Export/Blender/Club.blend`, text `gen_club.py` (latest section = v4.7), driven by
`gen_stick.py` (`make_stick`) or `gen_club.py` (`make_club`). Source copies: `Export/Blender/scripts/mannequin/*.py`
(load them into a .blend with `Export/Blender/scripts/load_scripts.py`). Keep the .py copies in sync after edits.

Do NOT use for new mannequin anims: Blender IK constraints for arms or legs, `bpy.ops.nla.bake`,
`fishman_helpers.make()` / `fishman_helpers.apply()`. They caused broken / snapping elbows, candy-wrapped wrists and
twisted knees.

What the pipeline does (and why):
1. Arms: analytic two-bone IK (`solve_arm3`) keeping the rest pose's elbow hinge plane. Blender IK with rotation
   jumped between two solutions frame to frame.
2. Elbow direction is continuous over the animation (`base_dirs`: 75% previous frame + 25% authored pole).
3. Free angles — weapon roll about its own axis, left-hand grip slide around the handle, elbow swing — are chosen over
   the WHOLE animation with Viterbi + Gaussian smoothing (`viterbi`, `smooth_path`, full 360° with circular distance),
   cost = skin twist + anatomical limits (`wrist_cost`). Per-frame greedy choice snapped late and jittered.
4. Weapon axis between keys follows a great circle independent of the keys' roll (`blend_club`); keys whose weapon
   directions are ~180° apart need an in-between key.
5. Reach limit `REACH = 0.96` of arm length (never a straight, undefined elbow).
6. Remaining forearm twist is shared with `lowerarm_twist_01/02` (`spread_twist`).
7. Legs: analytic IK with the knee pointing over the toes (`solve_leg2`, used by `apply_body`).
8. Every frame is keyed (no step 2) and quaternion signs are made continuous (`fix_quat_signs`).

Rig facts that break naive math (rig imported from `Export/MM_Stick_Slash_A.fbx`, armature `root`, faces -Y, right = -X):
- The Blender rest pose is NOT anatomically neutral (right wrist bent ~85°, twist ~170°). Measure twist relative to the
  stick-ready BASE pose (`skin_twist`) and bends anatomically (`wrist_swing`, `leg_twist`).
- Bone local Y is 90° off the head -> child direction. Use real head positions for axes, never bone Y.
- A hidden armature / hidden object is not evaluated (constraints, frame_set). Unhide before posing or previewing.
- Executing `fishman_helpers.py` (also via gen_club / gen_stick) sets the armature action to None.

Verify before exporting, and report the numbers to the user:
- `C['check']((action names...))`: min elbow bend (>= ~25°), elbow jump per frame (<= ~30°), skin twist
  (<= ~100° briefly), wrist bend (<= ~80°).
- `C['leg_twist']('l'/'r')` per frame: ~0.
- Look at side-by-side previews: `C['snap_club'](action, frames, spacing, axis, weapon='Club' | 'StickPrev')`.
- A key pose that strains a wrist: sample its weapon direction within ~50° and keep the lowest-cost one.

Export: armature only, `apply_scale_options='FBX_SCALE_UNITS'`, no leaf bones, current action only, scene unit
scale 1.0 (compare with `Export/MM_Throw.fbx`: UnitScaleFactor 100, root scale 0.01). Save the .blend in
`Export/Blender/`. The user then reimports in UE (Content Browser -> right click -> Reimport, then Save All).

Player dive roll `MM_Roll_Fwd` (v2, 54 f @ 60 fps = 0.88 s, in place; C++ moves the capsule at RollSpeed):
`scripts/mannequin/gen_roll.py` (on top of gen_club v4.7: whole-body pitch about X, body-local limb targets, world-fixed
contacts that slide back at the capsule speed, ground clearance solver, knee hint `solve_leg_h` for the tuck) built
headless by `scripts/mannequin/build_roll.py` (Club.blend in, saves `Export/Blender/Roll.blend`, previews
`Export/Blender/compare/roll_strip.png` / `roll_world.png`, exports `Export/MM_Roll_Fwd.fbx`), UE import
`Tools/import_roll.py` (old asset in `Saved/Backup_Roll_v1/`, old FBX `Export/MM_Roll_Fwd_v1_backup.fbx`).
Roll.blend also holds a display-only knight mesh (`PlayerKnight_View`, rebound to `root` by
`scripts/mannequin/add_knight_to_roll.py`, run on `Roll_bones_only_backup.blend`; rerun after build_roll.py).
The user HAND-EDITED the roll in Roll.blend (2026-11-20: upper arms swing forward, right calf/foot f28-36; action is
now named `root1`). Do NOT re-run build_roll.py (it overwrites the edits); export with
`scripts/mannequin/export_roll_edited.py` (scene range 1-54), then `Tools/import_roll.py`. Generated v2 FBX:
`Export/MM_Roll_Fwd_v2_backup.fbx`.
`leg_twist` reads ~180 in the tucked frames: the toes point back past the folded knee there (like sitting on the heels),
which is expected; it must stay ~0 in the standing frames.

Player sword block v2 `MM_Stick_Block` (2026-12-04, 61 f @ 60 fps loop, static guard + breathing): `scripts/mannequin/
gen_block.py` (gen_club v4.7 IK; sword diagonal across the front, flat outward = edge in the frontal plane, left PALM
on the inner flat at BLADE_AT, left fingers at rest; push lunge, rear knee ~17 cm, rear ball fitted to the ground; hand
roll / palm angle / elbow swings searched once on the key pose) built by `build_block.py` on Roll.blend (display knight;
saves `Export/Blender/Block.blend`, previews `compare/block_*.png`, exports `Export/MM_Stick_Block.fbx`, old FBX
`MM_Stick_Block_v1_backup.fbx`), UE `Tools/import_block.py` (headless; old asset in Saved/Backup_Block_v1/).

Fishman boss anims v2 (2026-11-22, Fish_Slam / Fish_Jump_Slam / Fish_Stomp_R / Fish_Stomp_L; v1 `gen_fishman.py` is
superseded): `scripts/mannequin/gen_fishman_v2.py` (same keys/lengths as v1 + pass-through `between(...)` keys so the hands
arc in front of the body instead of passing through the shoulder; hand twist vs forearm dropped because SK_FishMan has
NO twist-bone weights; clavicles follow the arms) built headless by `build_fishman_v2.py` on Club.blend -> saves
`Export/Blender/Fishman_v2.blend` (v1 actions kept as `Fish_*_v1`, display mesh `FishMan_View`), previews
`compare/fishman_<anim>.png` (top v1, bottom v2), exports `Export/Fish_*.fbx` (previous: `Fish_*_before_v2.fbx`).
UE assets: `/Game/Characters/Fishman/Anims/`. Blender's FBX import shifts keys +1 frame (compare frame f with f+1).

Wolf boss mesh v2 (2026-11-22, `SK_Wolf` in Wolf_Rig.blend, ~2.4k tris): voxel-merged + decimated body, rebuilt snout
with jaw-weighted lower jaw, eyes/teeth/nose, rebuilt paws with 3 claws each; vertex colours `Col` + procedural fur in
`M_WolfPlaceholder` baked (Cycles, UV `UVMap`) to `Export/Textures/Wolf/T_Wolf_{BC,N}.png`, Blender material `M_Wolf`.
Hidden backups `SK_Wolf_*_backup` (never export them). Export: UNHIDE `root` first (a hidden armature is silently left
out of use_selection -> UE imports a rigid mesh with one bone "SK_Wolf", "Skeleton is missing bones", no anim plays;
check the FBX has 33 LimbNode/Cluster with io_scene_fbx.parse_fbx), select `root` + `SK_Wolf`, pose_position REST,
use_mesh_modifiers False, bake_anim False -> `Export/SK_Wolf.fbx`; UE `Tools/import_wolf.py` (headless -ExecutePythonScript,
existing SK_Wolf_Skeleton, materials in /Game/Characters/Wolf/Materials, old assets in Saved/Backup_Wolf_v1/).
Head front rebuilt as one loft from the neck cut at y=-180 (ears extruded from it, jaw back capped): the mesh is fully
manifold; check new parts with backface culling ON (Blender shows back faces, UE culls them -> hidden holes).
Weight transfers (Data Transfer) read the EVALUATED source: set the armature to REST first or weights land on wrong bones.
Tree boss mesh v2 (2026-11-22, `SK_Tree` in `Export/Blender/Tree_Rig.blend`, 990 tris): pieces voxel-merged + smoothed +
decimated (eyes/mouth kept as separate decimated pieces), weights transferred from the hidden original
`SK_Tree_Pieces_backup` (rest pose), colours + normals baked selected-to-active from that original to
`Export/Textures/Tree/T_Tree_{BC,N}.png`, material `M_Tree` (+ M_TreeEye, M_TreeMouth). Not yet re-exported to UE.
v3 (same day, 1608 tris): mouth + lips removed (jaw weights moved to trunk_02, jaw bone now drives nothing), new eyes
(glowing ball + slit pupil `M_TreePupil` + brow/lid tubes), hands rebuilt with 4 twig fingers each (hands, fingers, brows
use plain `M_TreeBark`). Bake source = the backup minus mouth/eyes/lips/old brows; images pre-filled with the bark
colour and baked with `bake.use_clear=False` (rays that miss would otherwise leave black patches).
Previous version: hidden `SK_Tree_v2_990_backup`.
v4 (same day): the USER added a mouth (2 flat lip plates + 14 spike teeth, 1740 tris); they had no weights -> copied
from the nearest body verts. Whole mesh re-UV'd (smart project) and baked from the procedural `M_TreePlaceholder`
(fake user; object-space bark ridges/cracks, moss at the roots, autumn leaves, pale teeth, dark mouth ellipse, AO, bump)
driven by the corner colour attribute `Region` (R = leaf, from the old texture's saturation; G = tooth; B = lip).
Slots now M_Tree / M_TreeEye / M_TreePupil (brows, hands, lips, teeth all in M_Tree). Before this: `SK_Tree_v3_UserMouth_backup`.
EEVEE previews can show a stale shader after node edits (async compile) -> preview procedural materials in Cycles.
v4 is in UE: export root + SK_Tree like the wolf (REST, FBX_SCALE_UNITS, no modifiers/anim) -> `Export/SK_Tree.fbx`
(old: `SK_Tree_v1_backup.fbx`), `Tools/import_tree.py` (headless -ExecutePythonScript; existing SK_Tree_Skeleton, textures
+ materials M_Tree/M_TreeEye(EyeGlow 8)/M_TreePupil in /Game/Characters/Tree/{Textures,Materials}, old assets in
Saved/Backup_Tree_v1/). SK_Tree has no physics asset assigned (never had; the mesh has no collision in TreeBoss).
Wolf (quadruped) anims: `Export/Blender/Wolf_Rig.blend` (scripts in `Export/Blender/scripts/wolf/`); use
`gen_wolf_small.build_manual()` (reads the visual pose per frame) instead of `nla.bake`.
