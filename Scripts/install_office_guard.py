"""Place the owner's stationary guard beside the office chair in a closed editor map."""
import datetime
import json
import shutil
from pathlib import Path
import unreal as u

ROOT = Path(__file__).resolve().parents[1]
assert '-run=pythonscript' in u.SystemLibrary.get_command_line().lower()
backup = ROOT / 'Saved/Backups' / ('office_guard_' + datetime.datetime.now().strftime('%Y%m%d_%H%M%S'))
backup.mkdir(parents=True)
shutil.copy2(ROOT / 'Content/Maps/PrisonLayout.umap', backup / 'PrisonLayout.umap')
assert u.EditorLoadingAndSavingUtils.load_map('/Game/Maps/PrisonLayout')
ed = u.get_editor_subsystem(u.EditorActorSubsystem)
assert not any(isinstance(a, u.GlistGuard) for a in ed.get_all_level_actors()), 'Patrol guard is already installed; use install_guard_patrol.py instead.'
world = u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()

def xyz(v):
    return [v.x, v.y, v.z]

def snapshot():
    result = {}
    for actor in ed.get_all_level_actors():
        if actor.actor_has_tag('NPC.Guard.Office'):
            continue
        rot = actor.get_actor_rotation()
        components = []
        for component in actor.get_components_by_class(u.StaticMeshComponent):
            components.append([component.get_name(), component.static_mesh.get_path_name() if component.static_mesh else None,
                               [component.get_material(i).get_path_name() if component.get_material(i) else None
                                for i in range(component.get_num_materials())]])
        result[actor.get_name()] = [xyz(actor.get_actor_location()), [rot.pitch, rot.yaw, rot.roll],
                                    xyz(actor.get_actor_scale3d()), components]
    return result

before = snapshot()
chair = next(actor for actor in ed.get_all_level_actors() if actor.get_name() == 'StaticMeshActor_1299')
assert 'Office_Chair' in ' '.join(c.static_mesh.get_path_name() for c in chair.get_components_by_class(u.StaticMeshComponent) if c.static_mesh)
source = '/Game/COP/Meshy_AI_Officer_Broadside_20261230_animated_mixamo_All_animation/SkeletalMeshes/'
stem = 'Meshy_AI_Officer_Broadside_20261230_animated_mixamo_All_animation'
mesh = u.load_asset(source + stem)
source_idle = u.load_asset(source + stem + 'Idle')
assert isinstance(mesh, u.SkeletalMesh) and isinstance(source_idle, u.AnimSequence)
assert mesh.skeleton == source_idle.get_editor_property('skeleton')
idle_path = '/Game/Prison/NPC/OfficeGuard/A_OfficeGuard_Idle'
idle = u.load_asset(idle_path) if u.EditorAssetLibrary.does_asset_exist(idle_path) else u.EditorAssetLibrary.duplicate_loaded_asset(source_idle, idle_path)
idle.set_editor_property('enable_root_motion', False)
idle.set_editor_property('force_root_lock', True)
assert u.EditorAssetLibrary.save_loaded_asset(idle)

position = chair.get_actor_location() + u.Vector(-120, -80, 0)
hit = u.SystemLibrary.line_trace_single(world, u.Vector(position.x, position.y, 100),
                                      u.Vector(position.x, position.y, -120), u.TraceTypeQuery.TRACE_TYPE_QUERY1,
                                      False, [chair], u.DrawDebugTrace.NONE, True)
assert hit is not None, 'Office floor was not found'
trace = hit.to_tuple()
assert trace[0], 'Office floor trace did not block'
floor_z = trace[5].z
bounds = mesh.get_bounds()
base_z = bounds.origin.z - bounds.box_extent.z
position.z = floor_z - base_z + 0.3
existing = [a for a in ed.get_all_level_actors() if a.actor_has_tag('NPC.Guard.Office')]
assert len(existing) <= 1
guard = existing[0] if existing else ed.spawn_actor_from_class(u.SkeletalMeshActor, position, u.Rotator(yaw=30))
guard.set_actor_label('Guard | Office idle')
guard.set_folder_path('Gameplay/NPCs')
guard.set_editor_property('tags', ['NPC.Guard.Office', 'NPC.IdleOnly'])
guard.set_actor_location(position, False, True)
guard.set_actor_rotation(u.Rotator(yaw=30), False)
guard.set_actor_scale3d(u.Vector(1, 1, 1))
component = guard.skeletal_mesh_component
component.set_skeletal_mesh_asset(mesh)
component.set_mobility(u.ComponentMobility.MOVABLE)
component.set_animation_mode(u.AnimationMode.ANIMATION_SINGLE_NODE)
component.override_animation_data(idle, True, True, 0.0, 1.0)
component.set_update_animation_in_editor(True)
component.set_collision_profile_name('BlockAllDynamic')
component.set_simulate_physics(False)
component.set_editor_property('visibility_based_anim_tick_option', u.VisibilityBasedAnimTickOption.ALWAYS_TICK_POSE_AND_REFRESH_BONES)
assert component.get_editor_property('animation_data').get_editor_property('saved_looping')
assert snapshot() == before, 'Existing scene actors were changed'
assert u.get_editor_subsystem(u.LevelEditorSubsystem).save_current_level()
report = dict(backup=str(backup), actor=guard.get_name(), mesh=mesh.get_path_name(), animation=idle.get_path_name(),
              position=xyz(position), floor_z=floor_z, reference_feet_z=base_z, height_cm=bounds.box_extent.z*2,
              chair=chair.get_name(), looping=True, playing=True, stationary=True, original_actors_preserved=len(before))
(ROOT / 'Saved/GuardNPC/placement.json').write_text(json.dumps(report, indent=2), encoding='utf-8')
u.log('GLIST_OFFICE_GUARD_PLACED ' + json.dumps(report))
