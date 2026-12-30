"""Move the blocked office spawn off the chair onto clear floor, preserving the rest of the map."""
import datetime
import json
import shutil
from pathlib import Path
import unreal as u

ROOT = Path(__file__).resolve().parents[1]
assert '-run=pythonscript' in u.SystemLibrary.get_command_line().lower()
backup = ROOT / 'Saved/Backups' / ('office_spawn_' + datetime.datetime.now().strftime('%Y%m%d_%H%M%S'))
backup.mkdir(parents=True)
shutil.copy2(ROOT / 'Content/Maps/PrisonLayout.umap', backup / 'PrisonLayout.umap')
assert u.EditorLoadingAndSavingUtils.load_map('/Game/Maps/PrisonLayout')
ed = u.get_editor_subsystem(u.EditorActorSubsystem)
world = u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
actors = ed.get_all_level_actors()
starts = [a for a in actors if isinstance(a, u.PlayerStart)]
assert len(starts) == 1, 'Expected one authored player start'
start = starts[0]
def transform(a):
    return [list(a.get_actor_location().to_tuple()), list(a.get_actor_rotation().to_tuple()), list(a.get_actor_scale3d().to_tuple())]
before = {a.get_name(): transform(a) for a in actors if a != start}
old_position = list(start.get_actor_location().to_tuple())
chair = next(a for a in actors if a.get_name() == 'StaticMeshActor_1299')
position = chair.get_actor_location() + u.Vector(30, 160, 0)
floor = u.SystemLibrary.line_trace_single(world, u.Vector(position.x, position.y, 100),
             u.Vector(position.x, position.y, -120), u.TraceTypeQuery.TRACE_TYPE_QUERY1,
             False, [start], u.DrawDebugTrace.NONE, True)
assert floor is not None and floor.to_tuple()[0], 'No walkable floor at the proposed spawn'
floor_z = floor.to_tuple()[5].z
position.z = floor_z + 110
overlap = u.SystemLibrary.capsule_trace_single(world, position, position + u.Vector(0, 0, .1),
                34 * 1.09, 90 * 1.09, u.TraceTypeQuery.TRACE_TYPE_QUERY1,
                False, [start], u.DrawDebugTrace.NONE, True)
assert overlap is None or not overlap.to_tuple()[0], 'The proposed spawn capsule overlaps furniture or a wall'
guard = next(a for a in actors if a.actor_has_tag('NPC.Guard.Office'))
rotation = u.MathLibrary.find_look_at_rotation(position, guard.get_actor_location() + u.Vector(0, 0, 110))
rotation.pitch = 0
rotation.roll = 0
start.modify()
start.set_actor_location(position, False, True)
start.set_actor_rotation(rotation, False)
start.set_actor_label('Office | Clear player spawn')
start.set_folder_path('Gameplay/Player spawns')
after = {a.get_name(): transform(a) for a in ed.get_all_level_actors() if a != start}
assert after == before, 'Existing scene actors were changed'
assert u.get_editor_subsystem(u.LevelEditorSubsystem).save_current_level()
report = dict(backup=str(backup), old_position=old_position, position=list(position.to_tuple()),
              floor_z=floor_z, capsule_clear=True, other_actors_preserved=len(before))
(ROOT / 'Saved/SpawnFix/placement.json').write_text(json.dumps(report, indent=2), encoding='utf-8')
u.log('GLIST_OFFICE_SPAWN_FIXED ' + json.dumps(report))
