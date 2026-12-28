"""Import the exported UI atlas as an ordinary UI texture; no runtime material compilation."""
from pathlib import Path
import unreal as u
root=Path(__file__).resolve().parents[1]
task=u.AssetImportTask();task.filename=str(root/'SourceAssets/PlayerVitals_StableAtlas.png')
task.destination_path='/Game/Prison/UI/Vitals';task.destination_name='T_VitalsStableAtlas'
task.automated=True;task.replace_existing=True;task.save=True
u.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
texture=u.load_asset(task.destination_path+'/'+task.destination_name);assert texture
texture.set_editor_property('lod_group',u.TextureGroup.TEXTUREGROUP_UI)
texture.set_editor_property('compression_settings',u.TextureCompressionSettings.TC_EDITOR_ICON)
texture.set_editor_property('mip_gen_settings',u.TextureMipGenSettings.TMGS_NO_MIPMAPS)
texture.set_editor_property('srgb',True)
assert u.EditorAssetLibrary.save_loaded_asset(texture)
u.log('STABLE_VITALS_ATLAS_IMPORTED')
