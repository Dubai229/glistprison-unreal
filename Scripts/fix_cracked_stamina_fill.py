"""Remove the mockup's baked-in half-empty stamina while keeping its cracked ink at the same scale."""
import unreal as u
A=u.EditorAssetLibrary;M=u.MaterialEditingLibrary
base='/Game/Prison/UI/Vitals/'
path=base+'M_CrackedVitals_StaminaFull'
mat=u.load_asset(path) if A.does_asset_exist(path) else A.duplicate_asset(base+'M_CrackedVitals_Ink_v2',path)
assert mat
nodes=[n for n in M.get_material_expressions(mat) if isinstance(n,u.MaterialExpressionCustom)]
assert len(nodes)==1
nodes[0].set_editor_property('code','''
float2 inkUV=Origin.xy+UV*Size.xy;
// The reference stamina is partly faded. Reuse its solid ink, mirrored, without stretching cracks.
if(Health<.5 && Origin.x>.1)
{
    float x=UV.x*Size.x*623.0;
    float section=floor(x/140.0);
    float local=frac(x/140.0);
    local=lerp(local,1.0-local,fmod(section,2.0));
    inkUV.x=(90.0+local*140.0)/623.0;
}
float3 c=Texture2DSample(Tex,TexSampler,inkUV).rgb;
float red=smoothstep(.018,.12,c.r-max(c.g,c.b)*2.1);
float ivory=smoothstep(.055,.24,min(c.r,c.g));
return float4(c,lerp(ivory,red,Health));
''')
M.recompile_material(mat);assert A.save_loaded_asset(mat)
name='MI_CrackedStaminaFull'
mi=u.load_asset(base+name) if A.does_asset_exist(base+name) else u.AssetToolsHelpers.get_asset_tools().create_asset(name,base.rstrip('/'),u.MaterialInstanceConstant,u.MaterialInstanceConstantFactoryNew())
M.set_material_instance_parent(mi,mat);M.set_material_instance_scalar_parameter_value(mi,'Health',0.)
assert A.save_loaded_asset(mi)
u.log('FULL_CRACKED_STAMINA_READY')
