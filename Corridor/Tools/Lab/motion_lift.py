"""Build the standalone Motion Lift bay from the existing Corridor industrial kit.
Run with UE's PythonScript commandlet. Never replace a saved map.
"""
import unreal as u

path = '/Game/Maps/L_MotionLift'
levels = u.get_editor_subsystem(u.LevelEditorSubsystem)
actors = u.get_editor_subsystem(u.EditorActorSubsystem)
assets = u.EditorAssetLibrary
assert not assets.does_asset_exist(path), 'Existing map left untouched'
assert levels.new_level(path)
cube = assets.load_asset('/Engine/BasicShapes/Cube')
cylinder = assets.load_asset('/Engine/BasicShapes/Cylinder')
mats = {}

def spawn(cls, name, xyz, rot=u.Rotator()):
    actor = actors.spawn_actor_from_class(cls, u.Vector(*xyz), rot)
    actor.set_actor_label('Lift_' + name)
    return actor

def part(name, pos, dim, mat='Trim', solid=False, tag='', rot=u.Rotator(), mesh=cube):
    a = spawn(u.StaticMeshActor, name, pos, rot)
    c = a.static_mesh_component
    if tag:
        c.set_mobility(u.ComponentMobility.MOVABLE)
        a.set_editor_property('tags', [tag])
    if mat not in mats:
        key = mat if mat in ['AgedAmber','Verdigris','Oxide','Phase/M_Phase','Phase/M_DualSteel'] else 'Lab'+mat
        mats[mat] = assets.load_asset('/Game/Lab/'+('' if '/' in key else 'M_')+key)
        assert mats[mat], key
    c.set_static_mesh(mesh)
    c.set_material(0,mats[mat])
    c.set_collision_profile_name(('BlockAllDynamic' if tag else 'BlockAll') if solid else 'NoCollision')
    c.set_cast_shadow(solid)
    a.set_actor_scale3d(u.Vector(*(d/100. for d in dim)))
    return a

def light(pos, power, radius, color=(.64,.84,1.), pitch=-90, yaw=0, shadow=False):
    a=spawn(u.RectLight,'Area',pos,u.Rotator(pitch=pitch,yaw=yaw))
    c=a.get_component_by_class(u.RectLightComponent)
    c.set_mobility(u.ComponentMobility.MOVABLE)
    for k,v in dict(intensity_units=u.LightUnits.CANDELAS,source_width=170.,source_height=90.,
                    attenuation_radius=radius,cast_shadows=shadow).items():
        c.set_editor_property(k,v)
    c.set_light_color(u.LinearColor(*color,1.))
    c.set_intensity(power)

def equipment(name,x,y,z,width,angle):
    mesh=assets.load_asset('/Game/Lab/Phase/'+name+'/StaticMeshes/'+name)
    a=spawn(u.StaticMeshActor,name,(x,y,z),u.Rotator(yaw=angle))
    c=a.static_mesh_component
    c.set_static_mesh(mesh)
    c.set_collision_profile_name('NoCollision')
    b=mesh.get_bounds()
    f=width/(2*max(b.box_extent.x,b.box_extent.y,b.box_extent.z))
    a.set_actor_scale3d(u.Vector(f,f,f))
    a.set_actor_location(u.Vector(x,y,z+(b.box_extent.z-b.origin.z)*f),False,False)

# Coordinates in cm. The lift is the only moving platform. Its six-metre
# stroke is also the radius of the two work planes, with a shared fixed foot.
from math import sqrt
cx,cy=900,-450
end=cx+300*sqrt(3)
lip=end+124
spawn(u.PlayerStart,'Entry',(75,-150,100),u.Rotator(pitch=9,yaw=90))
part('Back',(-120,0,530),(40,2400,1060),'Worn1',True)
part('Roof',(1020,0,1070),(2240,2400,20),'WornTop',True)
part('Basin',(1140,0,-1020),(2580,2400,38),'Recess',True)
for x,w,y in [(338,876,-150),((lip+2140)/2,2140-lip,150)]:
    part('Apron',(x,0,-22),(w,2400,44),'WornFloor',True)
    for i in [-1,1]:
        part('Walkway',(x,y+i*98,.4),(w,12,.6),'Frame')
        part('Route',(x,y+i*98,1),(w,2.5,.6),'Guide')
for x,sign,y in [(776,-1,-150),(lip,1,150)]:
    part('Foundation',(x+sign*24,0,-518),(48,2400,948),'Recess',True)
    part('DockLine',(x+sign*10,y,1),(10,264,1),'Guide')
    for i in [-1,1]:
        for j in range(5):
            part('Stripe',(x+sign*18,y+i*(149+36*j),1),(24,16,1),'AgedAmber',rot=u.Rotator(yaw=30))
        for z in [-155,-388,-640,-875]:
            part('Horizontal',(x-sign*3,i*600,z),(12,1200,24),'Trim')
            part('Signal',(x-sign*11,i*600,z),(3,1100,5),'Guide')
        for j in range(4):
            part('Ram',(x+sign*6,i*(207+j*268),-515),(60,80,762),'SatinSteel')
        lo,hi=sorted([y+i*160,i*1160])
        # Stair access stays open on the left.
        if sign==-1 and i==-1: lo=-855
        for z in [38,86]:
            part('Fence',(x+sign*32,(lo+hi)/2,z),(7,hi-lo,7),'Trim',True)
        for j in range(6):
            yy=lo+(hi-lo)*j/5
            part('Post',(x+sign*32,yy,45),(10,12,90),'Frame',True)
            part('Cap',(x+sign*32,yy,89),(12,13,8),'AgedAmber')
for s in [-1,1]:
    part('Wall',(1020,s*1210,50),(2240,20,2020),'Recess',True)
    for n in range(9):
        x=28+248*n
        for z in [227,740]:
            part('Cassette',(x,s*1196,z),(241,7,497),'Phase/M_Phase')
        part('Fin',(x+122,s*1182,497),(17,35,1010),'Frame')
        part('Beacon',(x+122,s*1162,531),(6,4,238),'Guide')
    for z in [-450,-160,19,489,1000]:
        part('Beam',(1020,s*1177,z),(2240,39,27),'Trim')
        part('BeamLight',(1020,s*1155,z),(2230,4,4),'Guide')
    for x in [160,675,1240,1880]:
        part('Truss',(x,0,1020),(42,2400,78),'Frame')
        part('Lamp',(x,s*520,974),(105,390,18),'Recess')
        for k in [-1,1]:
            part('Louver',(x+k*24,s*520,962),(30,355,5),'Diffuser')
    for x in [283,1100,1875]:
        light((x,s*477,921),221.,1510.)
    light((1100,s*356,-398),67.,900.,(.02,.44,1.),90)
    for x in [450,1690]:
        for j in range(3):
            part('Riser',(x+j*53,s*1084,490),(43,43,980),'Oxide' if j==1 else 'SatinSteel',mesh=cylinder)
        for z in [130,410,690,948]:
            part('Clamp',(x+53,s*1084,z),(166,58,21),'Frame')
    equipment('SM_Winch',1810,150+s*472,0,249,90)

# Real walkable stair flight, landings and overlook. The leading lip is low
# so the near end of the track remains visible when looking down.
for j in range(32):
    x=71+30*j
    h=19*(j+1)
    part('Stair',(x,-1000,h-13),(30,250,26),'SatinSteel',True)
    part('Tread',(x-12,-1000,h+.35),(5,240,.7),'AgedAmber' if j%4==3 else 'Frame')
    for i in [-1,1]:
        part('Stringer',(x,-1000+i*122,h-17),(30,14,53),'Frame')
        if j%4==0:
            part('StairRod',(x,-1000+i*121,h+35),(6,6,89),'Frame',True)
for y in [-1121,-879]:
    part('Rail',(535,y,391),(1140,7,9),'Trim',True,rot=u.Rotator(pitch=32.35))
    part('Strip',(535,y,396),(1140,4,3),'AgedAmber',rot=u.Rotator(pitch=32.35))
part('Gallery',(1176,-771,592),(320,708,32),'Frame',True)
part('Grating',(1176,-771,608.5),(314,704,1),'Phase/M_DualSteel')
for x in [1030,1322]:
    part('Edge',(x,-771,609),(5,701,1),'Guide')
    part('Leg',(x,-1094,262),(31,31,681),'Trim')
    for y in [-839,-663,-469]:
        part('Stanchion',(x,y,652),(9,9,88),'Trim',True)
    part('Banister',(x,-647,696),(7,424,7),'SatinSteel',True)
part('EndCurb',(1176,-426,635),(319,15,54),'Frame',True)
part('EndLight',(1176,-426,663),(319,12,3),'Guide')
for y in [-575,-505]:
    for x in [1125,1227]:
        part('Survey',(x,y,610),(43,6,2),'AgedAmber')
for y in range(-810,-240,70):
    part('Path',(183,y,1),(8,34,1),'AgedAmber')
light((504,-878,742),102.,980.,(1.,.59,.27))
light((897,315,737),105.,1040.,(.55,.8,1.))

# A narrow, off-axis transit arch. Its inner opening is 4.44 m across.
for s in [-1,1]:
    part('PortalPost',(1160,s*240,35),(26,36,561),'Frame',True)
    part('PortalFace',(1145,s*240,151),(4,24,314),'Oxide')
    part('PortalLight',(1142,s*229,150),(3,5,292),'AgedAmber')
    part('Cap',(1160,s*240,318),(40,54,26),'AgedAmber')
    for z in [15,101,187,273]:
        part('Tie',(1160,s*240,z),(34,41,14),'SatinSteel')
part('PortalBeam',(1160,0,304),(26,475,28),'Frame',True)
part('PortalLamp',(1145,0,304),(5,425,4),'AgedAmber')
part('PortalTop',(1160,0,320),(14,402,2),'AgedAmber')
part('Dock',(lip,150,-12),(3,260,18),'Verdigris',False,'LiftDock')
for i in [-1,1]:
    part('Receiver',(lip+22,150+i*135,2),(44,10,4),'Guide')
    part('Partition',(1990,150+i*(141+(1050-i*150)/2),510),(36,1050-i*150,1020),'Worn2',True)
    part('Jamb',(1962,150+i*138,163),(41,28,326),'Frame',True)
    part('ExitLight',(1940,150+i*138,158),(5,6,304),'Guide')
    part('Tunnel',(2070,150+i*144,160),(146,16,320),'Trim',True)
part('Header',(1990,150,680),(38,292,740),'Phase/M_DualSteel',True)
part('HeadLight',(1950,150,316),(19,306,9),'Guide')
part('End',(2131,150,153),(18,282,306),'Diffuser',True)
part('Door',(1990,150,150),(22,261,300),'Frame',True,'LiftGate')
for j in range(6):
    part('DoorLeaf',(1975,150,24+j*50),(8,254,48),'SatinSteel',False,'GateDetail')
light((1830,130,482),82.,849.)
light((2060,150,281),15.,447.)

# Only the carrier and its trim move. There is no second motor to select.
part('Shuttle',(cx,cy,-17),(240,266,34),'Frame',True,'LiftShuttle')
part('Plate',(cx,cy,.5),(227,252,1),'Phase/M_DualSteel',False,'DeckDetail')
for i in [-1,1]:
    part('Glow',(cx,cy+i*126,1),(236,9,2),'AgedAmber',False,'DeckDetail')
    part('Trim',(cx+i*117,cy,1),(6,248,2),'Verdigris',False,'DeckDetail')
    part('Skirt',(cx+i*122,cy,-16),(5,258,11),'AgedAmber',False,'DeckDetail')
    part('Rail',(cx,cy+i*129,54),(210,6,10),'Trim',True,'DeckDetail')
    part('Stripe',(cx,cy+i*129,61),(212,5,4),'AgedAmber',False,'DeckDetail')
    for j in [-1,1]:
        part('Stanchion',(cx+j*100,cy+i*129,26),(10,9,59),'Frame',True,'DeckDetail')
        part('Block',(cx+j*95,cy+i*110,-43),(39,39,22),'SatinSteel',False,'DeckDetail')
        part('Socket',(cx+j*40,cy+i*40,1.7),(34,5,1),'Guide',False,'DeckDetail')
        part('Socket',(cx+j*55,cy+i*29,1.7),(5,24,1),'Guide',False,'DeckDetail')
# Vertical track datum and matching foot marks remain fixed in the bay.
for y in [cy-173,cy+173]:
    part('Datum',(780,y,305),(10,8,610),'Recess')
    part('Ruler',(774,y,305),(3,4,608),'Guide')
    for j in range(7):
        part('Scale',(772,y,j*100+4),(3,22,4),'Guide')

# The vertical elevator is an independent reference object. Its motion is
# never assigned to the horizontal carrier used for the passage.
ex,ey=450,-150
part('ElevatorBack',(ex,ey+188,305),(280,20,610),'Recess',True)
for yy in [ey-173,ey+173]:
    part('ElevatorRail',(ex,yy,305),(10,10,610),'Trim',True)
    part('ElevatorRuler',(ex-12,yy,305),(3,4,608),'Guide')
    for j in range(7):
        part('ElevatorScale',(ex-14,yy,j*100+4),(3,22,4),'Guide')
part('ElevatorCar',(ex,ey,-17),(240,266,34),'Frame',True,'LiftElevator')
part('ElevatorPlate',(ex,ey,.5),(227,252,1),'Phase/M_DualSteel',False,'ElevatorDetail')
for i in [-1,1]:
    part('ElevatorGlow',(ex,ey+i*126,1),(236,9,2),'AgedAmber',False,'ElevatorDetail')
    part('ElevatorTrim',(ex+i*117,ey,1),(6,248,2),'Verdigris',False,'ElevatorDetail')
    part('ElevatorSkirt',(ex+i*122,ey,-16),(5,258,11),'AgedAmber',False,'ElevatorDetail')
    part('ElevatorRailTop',(ex,ey+i*129,54),(210,6,10),'Trim',True,'ElevatorDetail')
    part('ElevatorStripe',(ex,ey+i*129,61),(212,5,4),'AgedAmber',False,'ElevatorDetail')
    for j in [-1,1]:
        part('ElevatorStanchion',(ex+j*100,ey+i*129,26),(10,9,59),'Frame',True,'ElevatorDetail')
        part('ElevatorBlock',(ex+j*95,ey+i*110,-43),(39,39,22),'SatinSteel',False,'ElevatorDetail')

# The current route uses one edit plane from the right-side overlook. Keep the
# old staircase code above harmless for archived scripts, then strip those
# unused pieces before saving a newly generated map.
REMOVE_PREFIXES=('Lift_Stair','Lift_Tread','Lift_Stringer','Lift_StairRod',
                 'Lift_Rail','Lift_Strip','Lift_Gallery','Lift_Grating',
                 'Lift_Edge','Lift_Leg','Lift_Stanchion','Lift_Banister',
                 'Lift_EndCurb','Lift_EndLight','Lift_Survey','Lift_Path')
for a in list(actors.get_all_level_actors()):
    label=a.get_actor_label()
    if label=='Lift_ElevatorBack' or label.startswith(REMOVE_PREFIXES):
        actors.destroy_actor(a)
actors.set_selected_level_actors([])
assert levels.save_current_level()
assert levels.load_level(path)
for tag,count in [('LiftShuttle',1),('LiftDock',1),('LiftGate',1)]:
    assert sum(a.actor_has_tag(tag) for a in actors.get_all_level_actors())==count,tag
u.log('MOTION_LIFT_MAP_READY')
