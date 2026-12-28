"""Place the supplied Branches 12 cobweb under the lounge pipes, without reloading/saving the map."""
import datetime
import json
import shutil
from pathlib import Path
import unreal as u

root = Path(__file__).resolve().parents[1]
editor = u.get_editor_subsystem(u.EditorActorSubsystem)
worlds = u.get_editor_subsystem(u.UnrealEditorSubsystem)
assert worlds.get_editor_world().get_path_name().startswith('/Game/Maps/PrisonLayout.'), 'Open PrisonLayout first.'
assert not worlds.get_game_world(), 'Stop Play first.'
actors = editor.get_all_level_actors()
by_name = {a.get_name(): a for a in actors}
west = by_name.get('StaticMeshActor_1487')
north = by_name.get('StaticMeshActor_442')
assert west and north and west.get_actor_label().startswith('Bare Wall') and north.get_actor_label().startswith('Bare Wall'), 'Lounge corner walls not found.'
wc, we = west.get_actor_bounds(False)
nc, ne = north.get_actor_bounds(False)
x, y = wc.x + we.x + 1.5, nc.y - ne.y - 1.5
assert -3650 < x < -3200 and 250 < y < 320, 'Lounge corner has moved; check placement.'
mesh = u.load_asset('/Game/TEX_MACHINA/Spider_Webs/Mesh/SM_SpiderWeb_Plane')
material = u.load_asset('/Game/TEX_MACHINA/Spider_Webs/Materials/Web_Branches/MI_Web_Branches_12')
assert mesh and material, 'Spider web pack is missing.'
label = 'Lounge | Cobweb under pipes'
existing = [a for a in actors if a.get_actor_label() == label]
assert len(existing) <= 1, 'Duplicate lounge web actors found.'
if not globals().get('PIPE_WEB_PREVIEW_ONLY', False):
    backup = root/'Saved/Backups'/('lounge_pipe_web_'+datetime.datetime.now().strftime('%Y%m%d_%H%M%S_%f'))
    backup.mkdir(parents=True)
    shutil.copy2(root/'Content/Maps/PrisonLayout.umap', backup/'PrisonLayout_Before.umap')
# The 110 cm plane bridges the corner diagonally, with its top below the pipe run.
reach = 110.0 / (2.0 ** 0.5)
position = u.Vector(x + reach/2, y - reach/2, 332.0)
with u.ScopedEditorTransaction('Add cobweb beneath lounge pipes'):
    actor = existing[0] if existing else editor.spawn_actor_from_class(u.StaticMeshActor, position)
    actor.modify()
    actor.set_actor_label(label)
    actor.set_folder_path('Prison/Lounge/Decor')
    actor.set_actor_location(position, False, True)
    actor.set_actor_rotation(u.Rotator(pitch=0, yaw=45, roll=90), False)
    actor.set_actor_scale3d(u.Vector(.55, .55, .55))
    component = actor.static_mesh_component
    component.modify()
    component.set_static_mesh(mesh)
    component.set_material(0, material)
    component.set_collision_profile_name('NoCollision')
    component.set_editor_property('cast_shadow', False)
    actor.set_actor_hidden_in_game(False)
    actor.set_is_temporarily_hidden_in_editor(False)
center, extent = actor.get_actor_bounds(False)
assert center.z + extent.z < 390 and center.z - extent.z > 270
(root/'Saved/lounge_pipe_web_report.json').write_text(json.dumps(dict(
    actor=actor.get_name(), material=material.get_path_name(),
    position=[position.x, position.y, position.z], size_cm=110,
    collision=False, map_saved=False), indent=2))
u.log('LOUNGE_PIPE_WEB_READY: original Branches 12 cobweb placed beneath pipes. Save the level when ready.')
