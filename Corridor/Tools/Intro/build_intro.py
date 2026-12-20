"""Create the stand-alone black chamber. Do not overwrite any existing level."""
import unreal as u
level='/Game/Maps/L_Intro'
assets=u.EditorAssetLibrary
levels=u.get_editor_subsystem(u.LevelEditorSubsystem)
actors=u.get_editor_subsystem(u.EditorActorSubsystem)
ed=u.MaterialEditingLibrary
assert not assets.does_asset_exist(level)
black='/Game/Intro/M_Black'
if assets.does_asset_exist(black):
    mat=assets.load_asset(black)
else:
    mat=u.AssetToolsHelpers.get_asset_tools().create_asset('M_Black','/Game/Intro',u.Material,u.MaterialFactoryNew())
    mat.set_editor_property('shading_model',u.MaterialShadingModel.MSM_UNLIT)
    c=ed.create_material_expression(mat,u.MaterialExpressionConstant3Vector,-260,0)
    c.set_editor_property('constant',u.LinearColor(0,0,0,1))
    assert ed.connect_material_property(c,'',u.MaterialProperty.MP_EMISSIVE_COLOR)
    ed.recompile_material(mat)
    assert assets.save_loaded_asset(mat,False)
assert levels.new_level(level)
cube=assets.load_asset('/Engine/BasicShapes/Cube')
def place(cls,label,pos):
    actor=actors.spawn_actor_from_class(cls,u.Vector(*pos),u.Rotator())
    actor.set_actor_label('Intro_'+label)
    return actor
def box(label,xyz,dims):
    obj=place(u.StaticMeshActor,label,xyz)
    c=obj.static_mesh_component
    c.set_static_mesh(cube)
    c.set_material(0,mat)
    c.set_collision_profile_name('BlockAll')
    c.set_cast_shadow(False)
    obj.set_actor_scale3d(u.Vector(*(d/100 for d in dims)))
box('Floor',(350,0,-10),(1140,1240,20))
box('Ceiling',(350,0,610),(1140,1240,20))
box('Back',(-210,0,300),(20,1240,600))
box('Left',(350,-610,300),(1100,20,600))
box('Right',(350,610,300),(1100,20,600))
box('Beyond',(910,0,300),(20,1240,600))
place(u.PlayerStart,'Spawn',(0,0,100))
place(u.IntroPortal,'Portal',(800,0,0))
pp=place(u.PostProcessVolume,'Exposure',(350,0,300))
pp.set_editor_property('unbound',True)
settings=pp.get_editor_property('settings')
for key in ['vignette_intensity','tone_curve_amount','blue_correction','expand_gamut','auto_exposure_min_brightness','auto_exposure_max_brightness','auto_exposure_bias','bloom_intensity','motion_blur_amount']:
    settings.set_editor_property('override_'+key,True)
    settings.set_editor_property(key,0.)
pp.set_editor_property('settings',settings)
actors.set_selected_level_actors([])
assert levels.save_current_level()
assert levels.load_level(level)
all_actors=actors.get_all_level_actors()
assert len([a for a in all_actors if isinstance(a,u.IntroPortal)])==1
assert len([a for a in all_actors if isinstance(a,u.PlayerStart)])==1
u.log('INTRO_MAP_OK')
