"""Build the standalone Sky Run shaft once in the UE 5.9 Python commandlet."""
import math
import unreal as u

path = '/Game/Maps/L_SkyRun'
assets = u.EditorAssetLibrary
levels = u.get_editor_subsystem(u.LevelEditorSubsystem)
actors = u.get_editor_subsystem(u.EditorActorSubsystem)
assert not assets.does_asset_exist(path), 'Refusing to overwrite a saved level'
assert levels.new_level(path)
cube = assets.load_asset('/Engine/BasicShapes/Cube')
cyl = assets.load_asset('/Engine/BasicShapes/Cylinder')
cache = {}
required = set()


def mat(name):
    if name not in cache:
        key = name if name.startswith(('M_', 'Phase/')) else 'M_Lab'+name
        cache[name] = assets.load_asset('/Game/Lab/'+key)
        assert cache[name], key
    return cache[name]


def spawn(kind, name, p, rot=u.Rotator()):
    a = actors.spawn_actor_from_class(kind, u.Vector(*p), rot)
    a.set_actor_label('Sky_'+name)
    return a


def box(name, p, dims, finish='Trim', solid=False, rot=u.Rotator(), tag='', mesh=cube):
    a = spawn(u.StaticMeshActor, name, p, rot)
    c = a.static_mesh_component
    if tag:
        c.set_mobility(u.ComponentMobility.MOVABLE)
        a.set_editor_property('tags', [tag])
        required.add(tag)
    c.set_static_mesh(mesh)
    c.set_material(0, mat(finish))
    c.set_collision_profile_name(('BlockAllDynamic' if tag else 'BlockAll') if solid else 'NoCollision')
    c.set_cast_shadow(solid)
    a.set_actor_scale3d(u.Vector(*(d/100 for d in dims)))
    return a


def light(p, power, reach, color=(.68, .86, 1.), pitch=-90, yaw=0):
    a = spawn(u.RectLight, 'Area', p, u.Rotator(pitch=pitch, yaw=yaw))
    c = a.get_component_by_class(u.RectLightComponent)
    c.set_mobility(u.ComponentMobility.MOVABLE)
    for k, v in dict(intensity_units=u.LightUnits.CANDELAS, source_width=280., source_height=160.,
                     attenuation_radius=float(reach), cast_shadows=False).items():
        c.set_editor_property(k, v)
    c.set_light_color(u.LinearColor(*color, 1.))
    c.set_intensity(float(power))


def beam(name, a, b, w, h, finish='Frame', solid=False):
    x, y, z = [b[i]-a[i] for i in range(3)]
    rot = u.Rotator(yaw=math.degrees(math.atan2(y,x)), pitch=math.degrees(math.atan2(z, math.hypot(x,y))))
    return box(name, [(a[i]+b[i])/2 for i in range(3)], (math.sqrt(x*x+y*y+z*z), w, h), finish, solid, rot)


def railing(a, b, count):
    for i in range(count+1):
        x,y,z = [a[j]+(b[j]-a[j])*i/count for j in range(3)]
        box('Post',(x,y,z+56),(9,9,112),'Frame',True)
        box('Cap',(x,y,z+110),(11,11,9),'M_AgedAmber')
    for h in (45,103,111):
        beam('Rail', (*a[:2],a[2]+h), (*b[:2],b[2]+h), 6, 6, 'Guide' if h==111 else 'SatinSteel', h!=111)


def landing(key,x1,x2,y1,y2,z,low=False):
    cx,cy = (x1+x2)/2,(y1+y2)/2
    w,d=x2-x1,y2-y1
    box(key,(cx,cy,z-12),(w,d,24),'WornFloor',True)
    box('Skirt',(cx,cy,z-33),(w-16,d-16,18),'Frame')
    for i in (-1,1):
        for j in (-1,1):
            x,y=cx+i*(w/2-24),cy+j*(d/2-24)
            color='M_AgedAmber' if low else 'Guide'
            box('Landing',(x-i*32,y,z+.6),(68,5,1),color)
            box('Landing',(x,y-j*32,z+.6),(5,68,1),color)
            if not low:
                box('Jack',(x,y,z-125),(32,32,180),'Frame',mesh=cyl)
                box('Coupling',(x,y,z-195),(45,45,20),'M_AgedAmber',mesh=cyl)
        box('Lip',(cx,cy+i*(d/2-4),z-10),(w,9,6),'M_AgedAmber' if low else 'Guide')
    if not low:
        light((cx,cy,z+535),125,950)


def chevron(x,y,z,yaw):
    for i in [-1,1]:
        r=math.radians(yaw)
        box('Direction',(x-16*math.cos(r)-i*18*math.sin(r),y-16*math.sin(r)+i*18*math.cos(r),z+1),
            (54,7,1.3),'Guide',rot=u.Rotator(yaw=yaw-i*47))


# Service shaft, panel bays, lowered maintenance level and suspended area lights.
spawn(u.PlayerStart,'Arrival',(-2200,-2120,100),u.Rotator(yaw=59,pitch=20))
box('Floor',(-450,100,-1720),(4600,5800,40),'Recess',True)
box('Roof',(-450,100,1340),(4600,5800,40),'WornTop',True)
for side in (-1,1):
    for swap in (False,True):
        length=4500 if swap else 5700
        count=9 if swap else 11
        pitch=length/count
        def wall(n,s,t,z,w,d,h,finish,solid=False):
            loc=(-450+s,100+side*(2850-t),z) if swap else (-450+side*(2250-t),100+s,z)
            box(n,loc,(w,d,h) if swap else (d,w,h),finish,solid)
        wall('Sheath',0,-15,-165,length+30,30,3040,'Recess',True)
        for i in range(count):
            s=(i+.5)*pitch-length/2
            for j in range(4):
                wall('Bay',s,1,-1320+756*j,pitch-14,8,738,
                     'Phase/M_DualSteel' if (i+j)%3==0 else 'Phase/M_Phase')
            wall('Rib',s-pitch/2,16,-165,36,58,3030,'Frame')
            wall('Beacon',s-pitch/2,47,-130,6,4,1780,'Guide' if i%3 else 'M_AgedAmber')
            wall('Light',s,11,743,pitch*.54,16,12,'Diffuser')
        for z in (-1560,-960,-220,520,1130):
            wall('Band',0,22,z,length,50,30,'Trim')
            wall('Line',0,49,z+12,length,3,3,'Guide')
for y in range(-2100,2600,720):
    box('Girder',(-450,y,1250),(4500,65,82),'Frame')
    for x in (-1900,-550,900):
        box('Canopy',(x,y,1190),(410,118,30),'Recess')
        for dy in (-27,27):
            box('Lamp',(x,y+dy,1173),(380,39,6),'Diffuser')
        light((x,y,1150),275,1850)
for x in (-1170,-65):
    for y in (-800,1530):
        box('ShaftPiston',(x,y,-1020),(118,118,1320),'SatinSteel',mesh=cyl)
        for z in (-1530,-900,-425):
            box('Cuff',(x,y,z),(156,156,49),'Frame',mesh=cyl)
            box('CuffLight',(x,y,z+27),(157,157,6),'Guide',mesh=cyl)
        light((x,y,-1410),115,1350,(.04,.42,1.),90)

landing('Start',-2440,-1400,-2350,-1160,0)
landing('C2',350,1150,-1660,-1080,-380)
landing('C3',200,1080,60,620,-380)
landing('C4',-100,1000,1900,2400,-860)
landing('Turn',-1940,-1490,1900,2340,-780)
landing('C5',-1980,-1300,-400,100,380)
landing('Finish',-1690,-1260,-1930,-1370,460)
for bounds in [(15,335,-1530,-1270,-700),(520,900,-660,-330,-850),
               (450,750,1050,1360,-1230),(-475,-125,1980,2240,-1250)]:
    landing('Catch',*bounds,low=True)
for a,b,n in [((-2425,-2330,0),(-2425,-1180,0),7),((-2425,-1180,0),(-1420,-1180,0),6),
              ((-1420,-2330,0),(-1420,-1540,0),5),((-2420,-2330,0),(-1420,-2330,0),5),
              ((365,-1645,-380),(1135,-1645,-380),5),((1135,-1645,-380),(1135,-1090,-380),3),
              ((220,75,-380),(220,600,-380),3),((985,1910,-860),(985,2380,-860),3),
              ((-80,2380,-860),(985,2380,-860),6),((-1920,2320,-780),(-1510,2320,-780),3),
              ((-1675,-1910,460),(-1275,-1910,460),3)]:
    railing(a,b,n)
for p in [(-2200,-1650,0,90),(-1910,-1400,0,0),(-1510,-1400,0,0),
          (790,-1400,-380,0),(1000,-1180,-380,90),(600,525,-380,90),
          (350,2110,-860,180),(0,2110,-860,180),(-1690,1990,-780,-90),(-1830,-314,380,-90)]:
    chevron(*p)
# Walkable panels are tagged independently. Top centres are specified exactly.
def plank(tag,x,y,z,dx,dy,dz,w):
    ang=math.atan2(dz,math.hypot(dx,dy))
    yaw=math.atan2(dy,dx)
    p=(x+12*math.sin(ang)*math.cos(yaw), y+12*math.sin(ang)*math.sin(yaw), z-12*math.cos(ang))
    rot=u.Rotator(yaw=math.degrees(yaw),pitch=math.degrees(ang))
    box(tag or 'Ramp',p,(math.hypot(dx,dy,dz),w,24),'WornFloor',True,rot,tag)


for i in range(6):
    plank('SkyBridge'+str(i),-1300+i*200,-1400,-25-i*50,200,0,-50,240)
plank('SkyJump',-100,-1400,-300,200,0,0,240)
for i in range(8):
    plank('SkyPlate'+str(i),600,700+160*i,-410-60*i,0,160,-60,288)
box('Duct',(696,1340,-501),(96,108,218),'Phase/M_DualSteel',True)
box('Caution',(696,1284,-596),(95,6,20),'M_AgedAmber')
for i in range(3):
    plank('SkyCatch'+str(i),-581.666667-i*183.333333,2110,-911.666667+i*36.666667,-550/3,0,110/3,280)
plank('SkyLip',-1110,2110,-820,-140,0,0,280)
plank('',-1710,1000,-200,0,-1800,1160,280)
for x in (-1848,-1572):
    railing((x,1900,-780),(x,100,380),12)
    beam('Edge',(x,1900,-779),(x,100,381),8,3,'Guide')
light((-1710,1420,-48),180,1100)
light((-1710,530,526),165,1020)
# East and west tracks, recessed amber sockets, deck floodlights.
for x,y,z,length,sign in [(1040,-580,-300,760,-1),(400,-580,-300,760,1),(-1870,-797.5,460,585,1)]:
    box('RunWall',(x-14*sign,y,z+55),(28,length,510),'Phase/M_DualSteel',True)
    for k in (-1,1):
        box('Jamb',(x-20*sign,y+k*(length/2-6),z+55),(38,12,550),'Frame')
        box('Inset',(x+sign,y,z+80+k*75),(4,length-25,8),'M_AgedAmber')
    for j in range(9):
        box('Clamp',(x+sign*2,y+(j-4)*length/10,z+5),(6,9,23),'SatinSteel')
    light((x+sign*220,y,z+320),73,740)
# Suspended service modules decorate the periphery, outside the three jump arcs.
for name,x,y,z,s in [('SM_Winch',-1490,-2120,0,185),('SM_Relay',1050,-1520,-380,124),
                      ('SM_Iris',962,439,-380,158),('SM_Winch',820,2210,-860,190),
                      ('SM_Relay',-1400,-80,380,145)]:
    m=assets.load_asset('/Game/Lab/Phase/'+name+'/StaticMeshes/'+name)
    if m:
        a=spawn(u.StaticMeshActor,name,(x,y,z),u.Rotator(yaw=90))
        component=a.static_mesh_component
        component.set_static_mesh(m)
        component.set_collision_profile_name('NoCollision')
        bounds=m.get_bounds()
        f=s/(2*max(bounds.box_extent.x,bounds.box_extent.y,bounds.box_extent.z))
        a.set_actor_scale3d(u.Vector(f,f,f))
        a.set_actor_location(u.Vector(x,y,z+(bounds.box_extent.z-bounds.origin.z)*f),False,False)
actors.set_selected_level_actors([])
assert len(required)==19
assert levels.save_current_level()
assert levels.load_level(path)
all_actors=actors.get_all_level_actors()
for tag in required:
    assert sum(a.actor_has_tag(tag) for a in all_actors)==1,tag
u.log('SKY_RUN_MAP_READY '+str(len(all_actors)))
