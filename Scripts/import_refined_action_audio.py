"""Import only newly added clips, leaving existing/open sound assets alone."""
from pathlib import Path
import unreal as u
root=Path(__file__).resolve().parents[1]
folder='/Game/Prison/Audio/Actions'
effects=u.load_asset('/Game/Prison/Audio/Settings/SC_Effects')
names=[f'{sex}Effort{i}' for sex in ['Female','Male'] for i in range(1,4)]+['MetalImpact']
for name in names:
 path=folder+'/S_'+name
 if not u.EditorAssetLibrary.does_asset_exist(path):
  task=u.AssetImportTask();task.filename=str(root/f'SourceAssets/CharacterFoley/{name}.wav')
  task.destination_path=folder;task.destination_name='S_'+name;task.automated=True;task.save=True
  u.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
  sound=u.load_asset(path);assert sound
  sound.set_editor_property('sound_class_object',effects);assert u.EditorAssetLibrary.save_loaded_asset(sound)
 sound=u.load_asset(path)
 assert sound and sound.get_editor_property('duration')>.1
 assert sound.get_editor_property('sound_class_object')==effects
for name in ['UISelect','KeypadTouch']:
 path=folder+'/S_'+name
 if not u.EditorAssetLibrary.does_asset_exist(path):
  sound=u.EditorAssetLibrary.duplicate_asset('/Game/Prison/Audio/S_KeypadSoftTap',path)
  assert sound
  sound.set_editor_property('sound_class_object',effects);sound.set_editor_property('volume',.7)
  assert u.EditorAssetLibrary.save_loaded_asset(sound)
u.log('REFINED_ACTION_AUDIO_READY')
