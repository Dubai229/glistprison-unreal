"""Read-only inventory of the owner's saved level in an isolated editor."""
import unreal as u,json
from pathlib import Path
u.EditorLoadingAndSavingUtils.load_map('/Game/Maps/PrisonLayout')
rows=[]
for a in u.get_editor_subsystem(u.EditorActorSubsystem).get_all_level_actors():
 for c in a.get_components_by_class(u.StaticMeshComponent):
  m=c.get_editor_property('static_mesh')
  if not m:continue
  n=m.get_path_name().lower()
  if any(k in n for k in ['billi','pool','cue','triangle','ball','book','ashtray','trash','bin','garbage','bench','barbell']):
   p,b=c.get_local_bounds()
   rows.append(dict(actor=a.get_name(),label=a.get_actor_label(),component=c.get_name(),mesh=m.get_path_name(),location=list(c.get_world_location().to_tuple()),rotation=list(c.get_world_rotation().to_tuple()),scale=list(c.get_world_scale().to_tuple()),min=list(p.to_tuple()),max=list(b.to_tuple()),physics=c.is_simulating_physics(),materials=[c.get_material(i).get_path_name() if c.get_material(i) else '' for i in range(c.get_num_materials())]))
Path(__file__).resolve().parents[1].joinpath('Saved/gameplay_props.json').write_text(json.dumps(rows,indent=2))
u.log('PROP_INVENTORY_READY '+str(len(rows)))
