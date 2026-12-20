"""Add the rotation lesson to an existing lab without rebuilding its other actors."""
import unreal as u
level='/Game/Maps/L_LabCorridor'
levels=u.get_editor_subsystem(u.LevelEditorSubsystem)
actors=u.get_editor_subsystem(u.EditorActorSubsystem)
assets=u.EditorAssetLibrary
assert levels.load_level(level)
old={a.get_actor_label():a for a in actors.get_all_level_actors()}
assert 'Lab_RotationPlug' not in old
assert abs(old['Lab_EndWall'].get_actor_location().x-3910)<.1
for key,a in old.items():
    if key.startswith('Lab_EndWall'):
        a.modify()
        pos=a.get_actor_location()
        assert a.set_actor_location(u.Vector(pos.x+500,pos.y,pos.z),False,True)
def material(name):
    m=assets.load_asset('/Game/Lab/M_Lab'+name)
    assert m
    return m
cube=assets.load_asset('/Engine/BasicShapes/Cube')
def box(name,loc,size,mat,solid=False):
    a=actors.spawn_actor_from_class(u.StaticMeshActor,u.Vector(*loc),u.Rotator())
    a.set_actor_label('Lab_Rotation'+name)
    c=a.static_mesh_component
    if name=='Plug':
        c.set_mobility(u.ComponentMobility.MOVABLE)
        a.set_editor_property('tags',['RotationExit'])
    c.set_static_mesh(cube)
    c.set_material(0,mat)
    c.set_collision_profile_name(('BlockAllDynamic' if name=='Plug' else 'BlockAll') if solid else 'NoCollision')
    c.set_cast_shadow(solid)
    a.set_actor_scale3d(u.Vector(*(d/100 for d in size)))
    return a
trim=material('Trim')
rail=material('Frame')
gap=material('Recess')
wall=[material('Worn'+str(i)) for i in range(4)]
# Keep the original floor through x=3920. Move only the far end wall.
box('Floor',(4170,0,-10),(500,340,20),material('WornFloor'),True)
box('Ceiling',(4170,0,310),(500,340,20),material('WornTop'),True)
for k,side in [(-1,'L'),(1,'R')]:
    box(side+'Wall',(4150,k*160,150),(500,20,300),gap,True)
    for i in range(2):
        box(side+'Tile'+str(i),(4025+250*i,k*149.8,147.5),(249.35,.4,275),wall[(i+k)%4])
    box(side+'Base',(4150,k*149.85,4.5),(500,.3,9),trim)
    box(side+'Upper',(4150,k*149.8,293),(500,.4,14),wall[0])
    box(side+'Pier',(3909.7,k*97.5,150),(20,105,300),wall[2 if k==1 else 1],True)
    box(side+'Skirt',(3899.35,k*101,5),(.45,96,10),trim)
box('Header',(3909.7,0,250),(20,90,100),wall[3],True)
box('Plug',(3909.7,0,100),(20,90,200),wall[0],True)
for i,x in enumerate([3650,4160]):
    if i==1:
        box('Luminaire',(x,0,298.8),(92,166,2.4),trim)
        box('Diffuser',(x,0,297.4),(86,160,.6),material('Diffuser'))
    else:
        old['Lab_Diffuser_09'].static_mesh_component.set_material(0,material('Diffuser'))
        x=3700
    a=actors.spawn_actor_from_class(u.RectLight,u.Vector(x,0,295),u.Rotator(pitch=-90))
    a.set_actor_label('Lab_RotationLight'+str(i))
    c=a.get_component_by_class(u.RectLightComponent)
    c.set_mobility(u.ComponentMobility.MOVABLE)
    for prop,val in [('intensity_units',u.LightUnits.CANDELAS),('source_width',150.),('source_height',80.),('attenuation_radius',460.),('cast_shadows',True)]:
        c.set_editor_property(prop,val)
    c.set_light_color(u.LinearColor(.75,.91,1.,1.))
    c.set_intensity(11. if i==0 else 16.)
actors.set_selected_level_actors([])
assert levels.save_current_level()
assert levels.load_level(level)
found=[a for a in actors.get_all_level_actors() if a.actor_has_tag('RotationExit')]
assert len(found)==1
import os
script=os.path.abspath(os.path.join(u.Paths.project_dir(),'Tools/Lab/vent_wall.py'))
with open(script,encoding='utf8') as source:
    exec(compile(source.read(),script,'exec'),{'__name__':'vent_wall'})
u.log('ROTATION_EXIT_OK')
