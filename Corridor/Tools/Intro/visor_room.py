"""Prepare the intro chamber for the light carried by the aperture."""
import unreal as u
levels=u.get_editor_subsystem(u.LevelEditorSubsystem)
actors=u.get_editor_subsystem(u.EditorActorSubsystem)
assets=u.EditorAssetLibrary
tools=u.AssetToolsHelpers.get_asset_tools()
ed=u.MaterialEditingLibrary
path='/Game/Maps/L_Intro'
assert levels.load_level(path)
room={a.get_actor_label():a for a in actors.get_all_level_actors()}
def finish(name,base,amb,floor=False):
    folder='/Game/Intro'
    m=assets.load_asset(folder+'/'+name) if assets.does_asset_exist(folder+'/'+name) else tools.create_asset(name,folder,u.Material,u.MaterialFactoryNew())
    assert m
    m.modify()
    ed.delete_all_material_expressions(m)
    def node(cls,x,y,**props):
        n=ed.create_material_expression(m,cls,x,y)
        for k,v in props.items(): n.set_editor_property(k,v)
        return n
    if floor:
        # Broad, barely visible joints give the player depth cues. Filter at grazing angles.
        p=node(u.MaterialExpressionWorldPosition,-1100,-50)
        ip=u.CustomInput()
        ip.set_editor_property('input_name','Pos')
        mask=node(u.MaterialExpressionCustom,-790,-60,inputs=[ip],
            output_type=u.CustomMaterialOutputType.CMOT_FLOAT1,code="""
float2 uv = (Pos.xy + float2(40,60))/120;
float2 fw = max(fwidth(uv),0.0001);
float2 d = abs(frac(uv+0.5)-0.5);
float2 seam = saturate((0.004-d)/fw+0.5)*saturate(0.012/fw);
float occlusion = saturate(min(800-Pos.x, min(Pos.x+200,600-abs(Pos.y)))/48);
return (1.0 - 0.44*max(seam.x,seam.y))*(0.53+0.47*occlusion);
""")
        assert ed.connect_material_expressions(p,'',mask,'Pos')
    for i,(rgb,target) in enumerate([(base,u.MaterialProperty.MP_BASE_COLOR),(amb,u.MaterialProperty.MP_EMISSIVE_COLOR)]):
        color=node(u.MaterialExpressionConstant3Vector,-540,310*i,constant=u.LinearColor(*rgb,1))
        if floor:
            out=node(u.MaterialExpressionMultiply,-230,310*i)
            assert ed.connect_material_expressions(color,'',out,'A')
            assert ed.connect_material_expressions(mask,'',out,'B')
        else:
            out=color
        assert ed.connect_material_property(out,'',target)
    rough=node(u.MaterialExpressionConstant,-230,560,r=.78)
    assert ed.connect_material_property(rough,'',u.MaterialProperty.MP_ROUGHNESS)
    ed.recompile_material(m)
    assert assets.save_loaded_asset(m,False)
    return m
floor=finish('M_VisorFloor',(.20,.245,.29),(.006,.009,.014),True)
wall=finish('M_VisorWall',(.12,.145,.175),(.0022,.0035,.0055))
ceiling=finish('M_VisorCeiling',(.09,.11,.13),(.001,.0017,.0026))
for k in ['Floor','Left','Right','Back','Ceiling','Beyond']:
    c=room['Intro_'+k].static_mesh_component
    c.modify()
    c.set_material(0,floor if k=='Floor' else ceiling if k=='Ceiling' else wall)
# Keep the original collision stop behind the crossing plane.
face=room.get('Intro_FrontSurface')
if not face:
    face=actors.spawn_actor_from_class(u.StaticMeshActor,u.Vector(801,0,300),u.Rotator())
    face.set_actor_label('Intro_FrontSurface')
    face.static_mesh_component.set_static_mesh(assets.load_asset('/Engine/BasicShapes/Cube'))
    face.static_mesh_component.set_collision_profile_name('NoCollision')
    face.static_mesh_component.set_cast_shadow(False)
    face.set_actor_scale3d(u.Vector(.01,12,6))
face.static_mesh_component.set_material(0,wall)
actors.set_selected_level_actors([])
assert levels.save_current_level()
assert levels.load_level(path)
room={a.get_actor_label():a for a in actors.get_all_level_actors()}
assert room['Intro_Floor'].static_mesh_component.get_material(0).get_name()=='M_VisorFloor'
assert str(room['Intro_FrontSurface'].static_mesh_component.get_collision_profile_name())=='NoCollision'
u.log('VISOR_ROOM_READY')
