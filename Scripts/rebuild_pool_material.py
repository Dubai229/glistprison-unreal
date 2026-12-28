"""Rebuild only the newly added ball material; never touch authored scene materials."""
import unreal as u
m=u.load_asset('/Game/Prison/Materials/M_PoolBall');assert m
lib=u.MaterialEditingLibrary
def node(cls):return lib.create_material_expression(m,cls)
def connect(a,b,pin):
 ok=lib.connect_material_expressions(a,'',b,pin)
 if not ok and pin=='Input':ok=lib.connect_material_expressions(a,'',b,'')
 assert ok,(b.get_class().get_name(),pin)
color=node(u.MaterialExpressionVectorParameter);color.set_editor_property('parameter_name','BallColor');color.set_editor_property('default_value',u.LinearColor(.9,.6,.05,1))
stripe=node(u.MaterialExpressionScalarParameter);stripe.set_editor_property('parameter_name','Stripe');stripe.set_editor_property('default_value',0)
uv=node(u.MaterialExpressionTextureCoordinate);mask=node(u.MaterialExpressionComponentMask);mask.set_editor_property('g',True);mask.set_editor_property('r',False);connect(uv,mask,'Input')
sub=node(u.MaterialExpressionSubtract);sub.set_editor_property('const_b',.5);connect(mask,sub,'A')
absolute=node(u.MaterialExpressionAbs);connect(sub,absolute,'Input')
edge=node(u.MaterialExpressionSubtract);edge.set_editor_property('const_b',.20);connect(absolute,edge,'A')
sharp=node(u.MaterialExpressionMultiply);sharp.set_editor_property('const_b',100);connect(edge,sharp,'A')
threshold=node(u.MaterialExpressionClamp);connect(sharp,threshold,'Input')
mul=node(u.MaterialExpressionMultiply);connect(threshold,mul,'A');connect(stripe,mul,'B')
white=node(u.MaterialExpressionConstant3Vector);white.set_editor_property('constant',u.LinearColor(.91,.89,.82))
lerp=node(u.MaterialExpressionLinearInterpolate);connect(color,lerp,'A');connect(white,lerp,'B');connect(mul,lerp,'Alpha');assert lib.connect_material_property(lerp,'',u.MaterialProperty.MP_BASE_COLOR)
rough=node(u.MaterialExpressionConstant);rough.set_editor_property('r',.22);assert lib.connect_material_property(rough,'',u.MaterialProperty.MP_ROUGHNESS)
lib.recompile_material(m);assert u.EditorAssetLibrary.save_loaded_asset(m)
u.log('POOL_MATERIAL_READY')
