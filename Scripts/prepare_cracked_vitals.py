"""Import the owner's unmodified mockup and create native UI ink masks (no level edits)."""
from pathlib import Path
import unreal as u
root=Path(__file__).resolve().parents[1]
A=u.EditorAssetLibrary;M=u.MaterialEditingLibrary
base='/Game/Prison/UI/Vitals'
tex_path=base+'/T_CrackedVitals_Reference'
tex=u.load_asset(tex_path) if A.does_asset_exist(tex_path) else None
if not tex:
 task=u.AssetImportTask();task.filename=str(root/'SourceAssets/PlayerVitals_CrackedReference.png');task.destination_path=base;task.destination_name='T_CrackedVitals_Reference';task.automated=True;task.save=True
 u.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task]);tex=u.load_asset(tex_path)
assert tex
tex.set_editor_property('srgb',True)
tex.set_editor_property('compression_settings',u.TextureCompressionSettings.TC_EDITOR_ICON)
tex.set_editor_property('mip_gen_settings',u.TextureMipGenSettings.TMGS_NO_MIPMAPS)
tex.set_editor_property('lod_group',u.TextureGroup.TEXTUREGROUP_UI)
tex.set_editor_property('address_x',u.TextureAddress.TA_CLAMP);tex.set_editor_property('address_y',u.TextureAddress.TA_CLAMP)
assert A.save_loaded_asset(tex)
name='M_CrackedVitals_Ink_v2'
mat=u.load_asset(base+'/'+name) if A.does_asset_exist(base+'/'+name) else u.AssetToolsHelpers.get_asset_tools().create_asset(name,base,u.Material,u.MaterialFactoryNew())
if not M.get_material_expressions(mat):
 mat.set_editor_property('material_domain',u.MaterialDomain.MD_UI)
 mat.set_editor_property('blend_mode',u.BlendMode.BLEND_TRANSLUCENT)
 def expr(cls,**props):
  n=M.create_material_expression(mat,cls)
  for k,v in props.items():n.set_editor_property(k,v)
  return n
 code=expr(u.MaterialExpressionCustom,output_type=u.CustomMaterialOutputType.CMOT_FLOAT4)
 inputs=[]
 for key in ('Tex','UV','Health','Origin','Size'):
  inp=u.CustomInput();inp.set_editor_property('input_name',key);inputs.append(inp)
 code.set_editor_property('inputs',inputs)
 code.set_editor_property('code','''
 float3 c=Texture2DSample(Tex,TexSampler,Origin.xy+UV*Size.xy).rgb;
 // Key the red or ivory ink in the supplied reference; floor and cracks stay transparent.
 float red=smoothstep(.018,.12,c.r-max(c.g,c.b)*2.1);
 float ivory=smoothstep(.055,.24,min(c.r,c.g));
 float alpha=lerp(ivory,red,Health);
 return float4(c,alpha);
 ''')
 for node,pin in [(expr(u.MaterialExpressionTextureObject,texture=tex),'Tex'),(expr(u.MaterialExpressionTextureCoordinate),'UV'),(expr(u.MaterialExpressionVectorParameter,parameter_name='InkOrigin',default_value=u.LinearColor(0,0,0,0)),'Origin'),(expr(u.MaterialExpressionVectorParameter,parameter_name='InkSize',default_value=u.LinearColor(1,1,0,0)),'Size'),(expr(u.MaterialExpressionScalarParameter,parameter_name='Health',default_value=1.),'Health')]:
  assert M.connect_material_expressions(node,'',code,pin)
 color=expr(u.MaterialExpressionComponentMask,r=True,g=True,b=True)
 opacity=expr(u.MaterialExpressionComponentMask,r=False,g=False,b=False,a=True)
 assert M.connect_material_expressions(code,'',color,'')
 assert M.connect_material_expressions(code,'',opacity,'')
 assert M.connect_material_property(color,'',u.MaterialProperty.MP_EMISSIVE_COLOR)
 assert M.connect_material_property(opacity,'',u.MaterialProperty.MP_OPACITY)
 M.recompile_material(mat);assert A.save_loaded_asset(mat)
for name,health in [('MI_CrackedHealth_v2',1.),('MI_CrackedStamina_v2',0.)]:
 mi=u.load_asset(base+'/'+name) if A.does_asset_exist(base+'/'+name) else u.AssetToolsHelpers.get_asset_tools().create_asset(name,base,u.MaterialInstanceConstant,u.MaterialInstanceConstantFactoryNew())
 M.set_material_instance_parent(mi,mat);M.set_material_instance_scalar_parameter_value(mi,'Health',health)
 assert A.save_loaded_asset(mi)
u.log('CRACKED_VITALS_ASSETS_READY')
