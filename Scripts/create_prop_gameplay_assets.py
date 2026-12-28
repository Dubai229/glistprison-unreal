"""Create new pool material and short prop foley only from the owner's connected sound library."""
import unreal as u
import wave,array,math
from pathlib import Path
root=Path(__file__).resolve().parents[1]
effects=u.load_asset('/Game/Prison/Audio/Settings/SC_Effects')
tools=u.AssetToolsHelpers.get_asset_tools()
for name,surface,token,action in [('PropBook','CarpetWood1','CarpetWood','land'),('PropMetal','Metal2','metal2','land'),('PropCeramic','Glass1','Glass','land'),('PropWood','Wood1','Wood','land')]:
 for i in range(1,4):
  folder=f'/Game/TWSFX_FS_Ultimate1/{surface}/WAV'
  choices=u.EditorAssetLibrary.list_assets(folder)
  matches=[p for p in choices if f'_{action}_{i:02}' in p]
  if not matches:matches=[p for p in choices if f'_landing_{i:02}' in p]
  assert matches,(name,surface)
  dst=f'/Game/Prison/Audio/Actions/S_{name}{i}'
  sound=u.load_asset(dst) if u.EditorAssetLibrary.does_asset_exist(dst) else u.EditorAssetLibrary.duplicate_asset(matches[0],dst)
  sound.set_editor_property('sound_class_object',effects);sound.set_editor_property('volume',.55)
  assert u.EditorAssetLibrary.save_loaded_asset(sound)
for name,surface,action,number,length in [('PoolBall','Wood2','walk',2,.12),('PoolCue','Wood1','walk',3,.11),('PoolRail','Wood1','land',2,.16),('PoolPocket','CarpetWood1','land',2,.28)]:
 choices=u.EditorAssetLibrary.list_assets(f'/Game/TWSFX_FS_Ultimate1/{surface}/WAV')
 source=next(p for p in choices if f'_{action}_{number:02}' in p or action=='land' and f'_landing_{number:02}' in p)
 tmp=root/f'Saved/{name}_source.wav';task=u.AssetExportTask();task.object=u.load_asset(source);task.filename=str(tmp);task.automated=True;task.replace_identical=True;task.prompt=False;task.exporter=u.SoundExporterWAV();assert u.Exporter.run_asset_export_task(task)
 with wave.open(str(tmp),'rb') as f:
  channels,width,rate,frames=f.getnchannels(),f.getsampwidth(),f.getframerate(),f.getnframes();data=f.readframes(frames)
 assert width==2
 samples=array.array('h',data);peak=max(range(len(samples)),key=lambda i:abs(samples[i]));start=max(0,peak//channels-int(rate*.008))*channels
 clip=samples[start:start+int(rate*length)*channels];maximum=max(abs(x) for x in clip) or 1
 for i in range(len(clip)):
  t=i/max(1,len(clip)-1);envelope=min(1,t/.025)*min(1,(1-t)/.3);clip[i]=int(clip[i]*min(2,18000/maximum)*envelope)
 dstfile=root/f'SourceAssets/PropAudio/{name}.wav';dstfile.parent.mkdir(exist_ok=True)
 with wave.open(str(dstfile),'wb') as f:f.setnchannels(channels);f.setsampwidth(2);f.setframerate(rate);f.writeframes(clip.tobytes())
 task=u.AssetImportTask();task.filename=str(dstfile);task.destination_path='/Game/Prison/Audio/Actions';task.destination_name='S_'+name;task.automated=True;task.replace_existing=True;task.save=True;tools.import_asset_tasks([task])
 sound=u.load_asset(task.destination_path+'/'+task.destination_name);sound.set_editor_property('sound_class_object',effects);assert u.EditorAssetLibrary.save_loaded_asset(sound)
path='/Game/Prison/Materials/M_PoolBall'
if not u.EditorAssetLibrary.does_asset_exist(path):
 m=tools.create_asset('M_PoolBall','/Game/Prison/Materials',u.Material,u.MaterialFactoryNew());lib=u.MaterialEditingLibrary
 def node(cls,x=0,y=0):return lib.create_material_expression(m,cls,x,y)
 color=node(u.MaterialExpressionVectorParameter);color.set_editor_property('parameter_name','BallColor');color.set_editor_property('default_value',u.LinearColor(.9,.6,.05,1))
 stripe=node(u.MaterialExpressionScalarParameter);stripe.set_editor_property('parameter_name','Stripe');stripe.set_editor_property('default_value',0)
 uv=node(u.MaterialExpressionTextureCoordinate);mask=node(u.MaterialExpressionComponentMask);mask.set_editor_property('g',True);mask.set_editor_property('r',False);assert lib.connect_material_expressions(uv,'',mask,'')
 sub=node(u.MaterialExpressionSubtract);sub.set_editor_property('const_b',.5);lib.connect_material_expressions(mask,'',sub,'A')
 absolute=node(u.MaterialExpressionAbs);assert lib.connect_material_expressions(sub,'',absolute,'')
 edge=node(u.MaterialExpressionSubtract);edge.set_editor_property('const_b',.20);assert lib.connect_material_expressions(absolute,'',edge,'A')
 sharp=node(u.MaterialExpressionMultiply);sharp.set_editor_property('const_b',100);assert lib.connect_material_expressions(edge,'',sharp,'A')
 threshold=node(u.MaterialExpressionClamp);assert lib.connect_material_expressions(sharp,'',threshold,'')
 mul=node(u.MaterialExpressionMultiply);lib.connect_material_expressions(threshold,'',mul,'A');lib.connect_material_expressions(stripe,'',mul,'B')
 white=node(u.MaterialExpressionConstant3Vector);white.set_editor_property('constant',u.LinearColor(.91,.89,.82))
 lerp=node(u.MaterialExpressionLinearInterpolate);lib.connect_material_expressions(color,'',lerp,'A');lib.connect_material_expressions(white,'',lerp,'B');lib.connect_material_expressions(mul,'',lerp,'Alpha');lib.connect_material_property(lerp,'',u.MaterialProperty.MP_BASE_COLOR)
 rough=node(u.MaterialExpressionConstant);rough.set_editor_property('r',.22);lib.connect_material_property(rough,'',u.MaterialProperty.MP_ROUGHNESS);lib.recompile_material(m);assert u.EditorAssetLibrary.save_loaded_asset(m)
u.log('PROP_GAMEPLAY_ASSETS_READY')
