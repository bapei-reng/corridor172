"""Create the independent 8 x 6 m mirror chamber once."""
import unreal as u
levels=u.get_editor_subsystem(u.LevelEditorSubsystem)
actors=u.get_editor_subsystem(u.EditorActorSubsystem)
assets=u.EditorAssetLibrary
path='/Game/Maps/L_Reflection'
assert not assets.does_asset_exist(path)
assert levels.new_level(path)
cube=assets.load_asset('/Engine/BasicShapes/Cube')
def spawn(cls,name,p,rot=u.Rotator()):
    a=actors.spawn_actor_from_class(cls,u.Vector(*p),rot)
    a.set_actor_label('Reflection_'+name)
    return a
def box(name,p,d,mat,solid=False):
    a=spawn(u.StaticMeshActor,name,p)
    c=a.static_mesh_component
    if name=='Lift':
        c.set_mobility(u.ComponentMobility.MOVABLE)
        a.set_editor_property('tags',['ReflectionLift'])
    c.set_static_mesh(cube)
    m=assets.load_asset('/Game/Lab/M_Lab'+mat)
    assert m
    c.set_material(0,m)
    c.set_collision_profile_name(('BlockAllDynamic' if name=='Lift' else 'BlockAll') if solid else 'NoCollision')
    c.set_cast_shadow(solid)
    a.set_actor_scale3d(u.Vector(*(v/100 for v in d)))
for side,x in enumerate([-10,810]):
    for i in range(3):
        box('Panel',(x,-200+200*i,150),(20,200,300),'Worn'+str((i+side)%4),True)
    box('Base',(x+(11 if not side else -11),0,5),(2,600,10),'Trim')
    box('Crown',(x+(11 if not side else -11),0,292),(2,600,16),'Recess')
for i in range(4):
    box('Left',(100+i*200,-310,150),(200,20,300),'Worn'+str(i),True)
for x in [165,635]:
    box('Right',(x,310,150),(330,20,300),'Worn2',True)
    box('Skirt',(x,299,5),(330,2,10),'Trim')
for x in [325,475]:
    box('DoorJamb',(x,299,116),(10,6,232),'Frame')
box('Header',(400,310,265),(140,20,70),'Worn1',True)
box('Lift',(400,310,115),(140,18,230),'Frame',True)
box('Indicator',(400,297,235),(150,4,3),'Guide')
for i in range(2):
    box('ReturnWall',(320+160*i,560,150),(20,480,300),'Worn'+str(i+1),True)
box('Cap',(400,810,150),(180,20,300),'Worn3',True)
for cx,cy,w,d in [(400,0,840,640),(400,560,180,480)]:
    box('Floor',(cx,cy,-10),(w,d,20),'WornFloor',True)
    box('Ceiling',(cx,cy,310),(w,d,20),'WornTop',True)
for x,y in [(190,-145),(190,145),(620,-145),(620,145),(400,545)]:
    box('LightFrame',(x,y,298),(120,70,4),'Recess')
    box('Light',(x,y,295),(112,62,2),'Diffuser')
    a=spawn(u.RectLight,'Softbox',(x,y,292),u.Rotator(pitch=-90))
    c=a.get_component_by_class(u.RectLightComponent)
    c.set_mobility(u.ComponentMobility.MOVABLE)
    for prop,val in [('intensity_units',u.LightUnits.CANDELAS),('source_width',104.),('source_height',64.),('attenuation_radius',540.),('cast_shadows',True)]:
        c.set_editor_property(prop,val)
    c.set_light_color(u.LinearColor(.71,.86,1.,1.))
    c.set_intensity(18.)
spawn(u.PlayerStart,'Spawn',(280,0,100))
pp=spawn(u.PostProcessVolume,'Exposure',(400,0,150))
pp.set_editor_property('unbound',True)
settings=pp.get_editor_property('settings')
for key,value in [('vignette_intensity',.12),('auto_exposure_min_brightness',0.),('auto_exposure_max_brightness',0.),('auto_exposure_bias',0.)]:
    settings.set_editor_property('override_'+key,True)
    settings.set_editor_property(key,value)
pp.set_editor_property('settings',settings)
actors.set_selected_level_actors([])
assert levels.save_current_level()
assert levels.load_level(path)
assert len([a for a in actors.get_all_level_actors() if a.actor_has_tag('ReflectionLift')])==1
u.log('REFLECTION_ROOM_READY')

# Use the same wall finish on freshly generated maps.
import os
finish_path=os.path.join(u.Paths.project_dir(),'Tools/Lab/metal_room.py')
with open(finish_path,encoding='utf-8-sig') as script:
    exec(compile(script.read(),finish_path,'exec'),{'__name__':'metal_room'})
