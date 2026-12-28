"""Give the static courtyard picnic tables accurate seating collision; never saves or reloads the map."""
import datetime
import shutil
from pathlib import Path
import unreal as u

root=Path(__file__).resolve().parents[1]
path='/Game/Prison/Props/outside/Meshy_AI_Rustic_Picnic_Table_Asset_Sheet_20261218_texture/StaticMeshes/Meshy_AI_Rustic_Picnic_Table_Asset_Sheet_20261218_texture'
preview=globals().get('OUTDOOR_BENCH_PREVIEW_ONLY',False)
assert not u.get_editor_subsystem(u.UnrealEditorSubsystem).get_game_world(), 'Stop Play before updating bench collision.'
mesh=u.load_asset(path)
assert mesh,'Outdoor picnic-table mesh not found.'
body=mesh.get_editor_property('body_setup')
assert body,'The picnic table has no BodySetup.'
if not preview:
    backup=root/'Saved/Backups'/('outdoor_bench_'+datetime.datetime.now().strftime('%Y%m%d_%H%M%S_%f'))
    backup.mkdir(parents=True)
    shutil.copy2(root/'Content'/Path(path.removeprefix('/Game/')+'.uasset'),backup/'PicnicTable_Before.uasset')
with u.ScopedEditorTransaction('Accurate collision on outdoor picnic-table seats'):
    mesh.modify();body.modify()
    body.set_editor_property('collision_trace_flag',u.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
    if not preview:
        assert u.EditorAssetLibrary.save_loaded_asset(mesh),'Could not save picnic-table collision.'
    # Refresh the existing components without changing their meshes, transforms, or materials.
    for actor in u.get_editor_subsystem(u.EditorActorSubsystem).get_all_level_actors():
        for component in actor.get_components_by_class(u.StaticMeshComponent):
            if component.static_mesh!=mesh:continue
            old=component.get_collision_enabled()
            component.set_collision_enabled(u.CollisionEnabled.NO_COLLISION)
            component.set_collision_enabled(old)
u.log('OUTDOOR_BENCH_COLLISION_READY: actual board surfaces; original map and placement preserved.')
