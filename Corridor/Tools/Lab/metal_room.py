"""Create a local, texture-free satin panel material for L_Reflection."""
import unreal as u
levels=u.get_editor_subsystem(u.LevelEditorSubsystem)
actors=u.get_editor_subsystem(u.EditorActorSubsystem)
assets=u.EditorAssetLibrary
ed=u.MaterialEditingLibrary
path='/Game/Maps/L_Reflection'
assert levels.load_level(path)
name='M_LabSatinSteel'
key='/Game/Lab/'+name
m=assets.load_asset(key) if assets.does_asset_exist(key) else u.AssetToolsHelpers.get_asset_tools().create_asset(name,'/Game/Lab',u.Material,u.MaterialFactoryNew())
if not ed.get_material_property_input_node(m,u.MaterialProperty.MP_BASE_COLOR):
    m.modify()
    ed.delete_all_material_expressions(m)
    def node(cls,x,y,**props):
        n=ed.create_material_expression(m,cls,x,y)
        for k,v in props.items(): n.set_editor_property(k,v)
        return n
    uv=node(u.MaterialExpressionTextureCoordinate,-820,-120)
    ip=u.CustomInput()
    ip.set_editor_property('input_name','PanelUV')
    tone=node(u.MaterialExpressionCustom,-480,-120,inputs=[ip],output_type=u.CustomMaterialOutputType.CMOT_FLOAT3,code="""
float2 edge = abs(frac(PanelUV+0.5)-0.5);
float2 pixel = max(fwidth(PanelUV),0.0001);
float2 seam = saturate(0.5+(0.0017-edge)/pixel);
float2 bevel = saturate(0.5+(0.0038-edge)/pixel);
float shade = 1 - 0.84*max(seam.x,seam.y) + 0.18*max(bevel.x,bevel.y);
return float3(0.29,0.295,0.3)*shade;
""")
    assert ed.connect_material_expressions(uv,'',tone,'PanelUV')
    assert ed.connect_material_property(tone,'',u.MaterialProperty.MP_BASE_COLOR)
    for i,(prop,value) in enumerate([(u.MaterialProperty.MP_METALLIC,.35),(u.MaterialProperty.MP_ROUGHNESS,.42),(u.MaterialProperty.MP_SPECULAR,.42)]):
        assert ed.connect_material_property(node(u.MaterialExpressionConstant,-310,120+i*100,r=value),'',prop)
    ed.recompile_material(m)
    assert assets.save_loaded_asset(m,False)
assert levels.load_level(path)
def walls():
    return [a for a in actors.get_all_level_actors() if a.get_actor_label().startswith(('Reflection_Panel','Reflection_Left','Reflection_Right','Reflection_Header','Reflection_ReturnWall','Reflection_Cap'))]
assert len(walls())==16,len(walls())
for a in walls():
    a.modify()
    c=a.static_mesh_component
    c.modify()
    c.set_material(0,m)
assert levels.save_current_level()
assert levels.load_level(path)
assert all(a.static_mesh_component.get_material(0).get_name()==name for a in walls())
u.log('SATIN_READY '+str(len(walls())))
