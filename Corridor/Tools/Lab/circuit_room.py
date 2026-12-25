"""Build the circuit chamber once, using the existing lab kit and stock UE primitives."""
import math
import unreal as u

path = '/Game/Maps/L_Circuit'
levels = u.get_editor_subsystem(u.LevelEditorSubsystem)
actors = u.get_editor_subsystem(u.EditorActorSubsystem)
assets = u.EditorAssetLibrary
assert not assets.does_asset_exist(path), 'Existing level left untouched'
assert levels.new_level(path)
cube = assets.load_asset('/Engine/BasicShapes/Cube')
materials = {}

def spawn(cls, label, pos, rot=u.Rotator()):
    actor = actors.spawn_actor_from_class(cls, u.Vector(*pos), rot)
    actor.set_actor_label('Circuit_' + label)
    return actor

def box(label, pos, dims, finish, solid=False, tag='', rot=u.Rotator()):
    actor = spawn(u.StaticMeshActor, label, pos, rot)
    component = actor.static_mesh_component
    moving = tag in ('CircuitLeaf', 'CircuitSignal')
    if moving:
        component.set_mobility(u.ComponentMobility.MOVABLE)
    if tag:
        actor.set_editor_property('tags', [tag])
    if finish not in materials:
        materials[finish] = assets.load_asset('/Game/Lab/M_Lab' + finish)
        assert materials[finish]
    component.set_static_mesh(cube)
    component.set_material(0, materials[finish])
    component.set_collision_profile_name(('BlockAllDynamic' if moving else 'BlockAll') if solid else 'NoCollision')
    component.set_cast_shadow(solid)
    actor.set_actor_scale3d(u.Vector(*(v/100 for v in dims)))
    return actor

# Eight-metre examination bay, with a separate passage behind the shutter.
for cx,cy,w,d in [(390,0,800,720),(931,175,282,200)]:
    box('Floor',(cx,cy,-10),(w,d,20),'WornFloor',True)
    box('Ceiling',(cx,cy,330),(w,d,20),'WornTop',True)
for s in [-1,1]:
    for i in range(4):
        x=97.5+195*i
        box('Panel',(x,s*360,160),(195,20,320),'Worn'+str(i),True)
        box('Upright',(x-96,s*347,160),(5,6,320),'Frame')
        box('Rail',(x,s*345,50),(188,8,6),'Trim')
        box('Guide',(x,s*340,52),(160,2,1),'Guide')
    box('Base',(390,s*345,10),(780,10,20),'Recess')
    box('Raceway',(390,s*340,300),(780,20,40),'Trim')
    box('CeilingTrack',(390,s*325,290),(780,12,12),'Recess')
for i in range(4):
    box('Back',(-10,-262.5+175*i,160),(20,175,320),'Worn'+str(i),True)
for y,d in [(-127.5,445),(302.5,95)]:
    box('ExitWall',(790,y,160),(20,d,320),'Worn2',True)
    box('Skirt',(778,y,9),(4,d,18),'Trim')
box('Header',(790,175,280),(20,160,80),'Worn0',True)
for y in (85,265):
    box('Jamb',(772,y,122),(18,20,244),'Recess',True)
    box('VerticalTrim',(761,y,122),(4,8,244),'Frame')
    box('Status',(758,y,140),(3,4,141),'Guide',False,'CircuitSignal')
    box('Return',(930,y,160),(280,20,320),'Worn1',True)
box('Lintel',(768,175,253),(26,200,26),'Recess')
box('Signal',(754,175,253),(4,140,5),'Guide',False,'CircuitSignal')
box('Door',(790,175,120),(18,160,240),'Recess',True,'CircuitLeaf')
for i in range(6):
    box('Shutter',(779,175,20+40*i),(5,156,38),'SatinSteel',False,'CircuitLeaf')
for y in (112,238):
    box('Reinforcement',(774,y,120),(6,9,237),'Trim',False,'CircuitLeaf')
for z in [14,226]:
    box('CrossBar',(771,175,z),(5,145,8),'Frame',False,'CircuitLeaf')
box('ReturnCap',(1080,175,160),(20,200,320),'Diffuser',True)
for y in (112,238):
    box('Track',(923,y,.3),(285,4,.6),'Diffuser')
    box('FloorGuide',(580,y,.3),(395,3,.6),'Guide')
    for x in range(390,780,52):
        box('Dash',(x,y,.8),(30,1.5,.5),'Diffuser')
for x in (122,318,514,710):
    box('Rib',(x,0,314),(13,660,12),'Trim')
for x,y in [(215,-150),(215,155),(605,-150),(605,155),(930,175)]:
    box('Fixture',(x,y,315),(158,78,10),'Recess')
    for off in (-18,18):
        box('Diffuser',(x,y+off,309),(146,29,3),'Diffuser')
    lamp=spawn(u.RectLight,'Softbox',(x,y,303),u.Rotator(pitch=-90))
    c=lamp.get_component_by_class(u.RectLightComponent)
    c.set_mobility(u.ComponentMobility.MOVABLE)
    for k,v in dict(intensity_units=u.LightUnits.CANDELAS,source_width=146.,source_height=64.,
                    attenuation_radius=610.,cast_shadows=True).items():
        c.set_editor_property(k,v)
    c.set_light_color(u.LinearColor(.73,.88,1.,1.))
    c.set_intensity(24.)

# Plane normal faces the entrance. The HUD uses this actor's actual transform.
yaw=-29.
c=math.cos(math.radians(yaw))
s=math.sin(math.radians(yaw))
def mount(label,x,y,z,dims,mat,solid=False,tag='',roll=0.):
    return box(label,(534+c*x-s*y,-92+s*x+c*y,155+z),dims,mat,solid,tag,
               u.Rotator(yaw=yaw,roll=roll))
mount('Board',6,0,0,(12,240,160),'Recess',True,'CircuitBoard')
mount('Cabinet',24,0,-10,(24,260,208),'Trim',True)
mount('Pedestal',18,0,-132,(55,210,46),'Recess',True)
for sign in [-1,1]:
    mount('Post',7,sign*128,0,(15,12,212),'Frame',True)
    mount('Bracket',6,0,sign*87,(16,246,12),'Recess')
    mount('Light',-3,0,sign*87,(3,181,2),'Guide')
    mount('Kick',0,sign*78,-131,(48,18,48),'Trim',True)
    for z in range(-67,71,16):
        mount('Vent',-1,sign*128,z,(3,9,5),'Recess')
for y in (-18,0,18):
    mount('Indicator',-4,y,-102,(5,12,5),'Guide',False,'CircuitSignal')
# Actual foreground guard. Perspective displacement changes with player position.
mount('CornerGuard',-7,119,79,(9,83,32),'Frame',True,'CircuitGuard',45.)
for off in range(-36,41,12):
    mount('GuardRib',-12,119+off*.7071,79-off*.7071,(1.4,5,32),'Trim',False,'',45.)
for y in range(-300,41,47):
    box('ServiceRiser',(764,y,160),(20,15,311),'Trim')
    for z in (29,272):
        box('Clamp',(762,y,z),(26,23,10),'Frame')
spawn(u.PlayerStart,'Entry',(192,-72,100))
actors.set_selected_level_actors([])
assert levels.save_current_level()
assert levels.load_level(path)
for tag,n in [('CircuitBoard',1),('CircuitGuard',1),('CircuitLeaf',11),('CircuitSignal',6)]:
    assert sum(a.actor_has_tag(tag) for a in actors.get_all_level_actors())==n,tag
u.log('CIRCUIT_ROOM_READY')
