"""Import action foley and inspect bench geometry; never save the level."""
import json
from pathlib import Path
import unreal as u
root=Path(__file__).resolve().parents[1]
folder='/Game/Prison/Audio/Actions'
tools=u.AssetToolsHelpers.get_asset_tools()
effects=u.load_asset('/Game/Prison/Audio/Settings/SC_Effects')
report=[]
for name in ['UISelect','KeypadTouch']:
 src='/Game/Prison/Audio/S_KeypadSoftTap';dst=folder+'/S_'+name
 sound=u.load_asset(dst) if u.EditorAssetLibrary.does_asset_exist(dst) else u.EditorAssetLibrary.duplicate_asset(src,dst)
 assert sound
 sound.set_editor_property('sound_class_object',effects)
 sound.set_editor_property('volume',.7)
 assert u.EditorAssetLibrary.save_loaded_asset(sound)
for surface,token in [('Sand1','Sand'),('Concrete2','Concrete2'),('Metal1','metal'),('ShallowWater-WetSurface1','ShallowWater')]:
 for i in range(1,4):
  src=f'/Game/TWSFX_FS_Ultimate1/{surface}/WAV/WAV_TomWinandySFX_-_FS_{token}_land_{i:02}'
  wave=u.load_asset(src)
  assert wave,src
  name={'Sand1':'LandSand','Concrete2':'LandConcrete','Metal1':'LandMetal','ShallowWater-WetSurface1':'LandWater'}[surface]+str(i)
  dst=folder+'/S_'+name
  sound=u.load_asset(dst) if u.EditorAssetLibrary.does_asset_exist(dst) else u.EditorAssetLibrary.duplicate_asset(src,dst)
  sound.set_editor_property('sound_class_object',effects)
  sound.set_editor_property('volume',.7)
  assert u.EditorAssetLibrary.save_loaded_asset(sound)
  report.append(dict(name=name,duration=sound.get_editor_property('duration')))
  task=u.AssetExportTask();task.object=wave;task.filename=str(root/f'Saved/AudioReview/{name}.wav')
  task.automated=True;task.replace_identical=True;task.prompt=False;task.exporter=u.SoundExporterWAV()
  u.Exporter.run_asset_export_task(task)
for file in sorted((root/'SourceAssets/CharacterFoley').glob('*.wav')):
 task=u.AssetImportTask();task.filename=str(file);task.destination_path=folder;task.destination_name='S_'+file.stem
 task.automated=True;task.replace_existing=True;task.save=True
 tools.import_asset_tasks([task])
 sound=u.load_asset(folder+'/'+task.destination_name);assert sound
 sound.set_editor_property('sound_class_object',effects);assert u.EditorAssetLibrary.save_loaded_asset(sound)
 report.append(dict(name=file.stem,duration=sound.get_editor_property('duration')))
(root/'Saved/action_audio_import.json').write_text(json.dumps(report,indent=2))
u.log('ACTION_AUDIO_IMPORT_PASS')
