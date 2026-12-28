"""Import only the extracted shoe view meshes, with no level or source-rig changes."""
from pathlib import Path
import unreal as u
root=Path(__file__).resolve().parents[1]
folder='/Game/Prison/Characters/FirstPersonFeetV2'
manager=u.InterchangeManager.get_interchange_manager_scripted()
for file in sorted((root/'SourceAssets/Characters/FirstPersonFeet').glob('*.glb')):
 pipeline=u.new_object(u.InterchangeGenericAssetsPipeline)
 pipeline.get_editor_property('material_pipeline').set_editor_property('import_materials',False)
 pipeline.get_editor_property('mesh_pipeline').set_editor_property('import_static_meshes',True)
 params=u.ImportAssetParameters();params.set_editor_property('is_automated',True)
 params.set_editor_property('override_pipelines',[u.SoftObjectPath(pipeline.get_path_name())])
 assert manager.import_asset(folder,manager.create_source_data(str(file)),params)
for path in u.EditorAssetLibrary.list_assets(folder):
 mesh=u.load_asset(path)
 if isinstance(mesh,u.StaticMesh):
  mesh.set_editor_property('allow_cpu_access',True)
  settings=mesh.get_editor_property('nanite_settings')
  settings.set_editor_property('enabled',False)
  mesh.set_editor_property('nanite_settings',settings)
  subsystem=u.get_editor_subsystem(u.StaticMeshEditorSubsystem)
  if subsystem:subsystem.set_nanite_settings(mesh,settings,True)
  assert u.EditorAssetLibrary.save_loaded_asset(mesh,False)
  u.log('FIRST_PERSON_SHOE '+mesh.get_path_name()+' '+str(mesh.get_bounding_box()))
u.log('FIRST_PERSON_SHOES_READY')
