"""Build the Spectrum teaching gallery from the existing lab kit (UE 5.8)."""
import unreal as u
path='/Game/Maps/L_Spectrum'
levels=u.get_editor_subsystem(u.LevelEditorSubsystem)
actors=u.get_editor_subsystem(u.EditorActorSubsystem)
assets=u.EditorAssetLibrary
assert not assets.does_asset_exist(path), 'Existing map left untouched'
assert levels.new_level(path)
cube=assets.load_asset('/Engine/BasicShapes/Cube')
mats={}
def spawn(cls,label,pos,rot=u.Rotator()):
    a=actors.spawn_actor_from_class(cls,u.Vector(*pos),rot)
    a.set_actor_label('SP_'+label)
    return a
def box(label,pos,dim,mat='Trim',solid=False,tag=''):
    a=spawn(u.StaticMeshActor,label,pos)
    c=a.static_mesh_component
    if tag:
        c.set_mobility(u.ComponentMobility.MOVABLE)
        a.set_editor_property('tags',[tag])
    if mat not in mats:
        mats[mat]=assets.load_asset('/Game/Lab/M_Lab'+mat)
        assert mats[mat],mat
    c.set_static_mesh(cube)
    c.set_material(0,mats[mat])
    c.set_collision_profile_name(('BlockAllDynamic' if tag else 'BlockAll') if solid else 'NoCollision')
    c.set_cast_shadow(solid)
    a.set_actor_scale3d(u.Vector(*(x/100 for x in dim)))
    return a
spawn(u.PlayerStart,'Origin',(175,0,100))
box('Back',(-10,0,180),(20,820,360),'SatinSteel',True)
box('End',(5720,0,180),(20,820,360),'SatinSteel',True)
for i in range(7):
    w=900 if i<6 else 310
    x=i*900+w/2
    box('Deck',(x,0,-10),(w,820,20),'Floor',True)
    box('Roof',(x,0,370),(w,820,20),'Ceiling',True)
    for d in (-1,1):
        box('Side',(x,d*420,180),(w,20,360),'SatinSteel',True)
        box('Rail',(x,d*404,28),(w,10,14),'Frame')
        box('Path',(x,60+d*93,.3),(w,3,.5),'Guide')
        for t in (-.29,0,.29):
            box('Rib',(x+w*t,d*405,180),(12,10,360),'Frame')
    for t in ([-.23,.23] if i<6 else [0]):
        p=x+w*t
        box('Gantry',(p,0,352),(68,820,14),'Trim')
        for s in [-1,1]:
            box('Lens',(p,s*173,343),(46,274,4),'Diffuser')
        lamp=spawn(u.RectLight,'Strip',(p,0,337),u.Rotator(pitch=-90))
        c=lamp.get_component_by_class(u.RectLightComponent)
        c.set_mobility(u.ComponentMobility.MOVABLE)
        for k,v in dict(intensity_units=u.LightUnits.CANDELAS,source_width=450.,source_height=60.,attenuation_radius=740.,cast_shadows=True).items():
            c.set_editor_property(k,v)
        c.set_light_color(u.LinearColor(.78,.9,1.,1.))
        c.set_intensity(48.)
    if i==6:
        for j in range(5):box('Finish',(5707,12+j*24,161),(4,10,70+j*15),'Guide')
        continue
    g=(i+1)*900
    for lo,hi in [(-410,-68),(188,410)]:
        box('Partition',(g,(lo+hi)/2,180),(20,hi-lo,360),'SatinSteel',True)
    box('Lintel',(g,60,308),(20,256,104),'Frame',True)
    box('Interlock',(g,60,128),(16,256,256),'Recess',True,'SpectrumGate'+str(i))
    for s in [-1,1]:
        box('Jamb',(g-12,60+s*134,131),(12,12,262),'Frame')
        box('Signal',(g-19,60+s*134,141),(2,3,181),'Guide')
    for j in range(i+1):
        box('Index',(g-12,60+(j-i*.5)*20,296),(6,9,28),'Guide')
    if i==2:
        # The only source is behind the player. A matching slit points back.
        for j in range(4):
            box('Return',(g-11,-235-j*16,150),(2,7,18+26*j),'Guide')
        continue
    for side in ([-1,1] if i==1 else [-1]):
        y=-229
        box('Sampler',(g+side*13,y,155),(6,248,248),'Recess')
        for sign in (-1,1):
            box('Strip',(g+side*17,y+sign*117,155),(3,3,221),'Guide')
            box('Rail',(g+side*17,y,155+sign*117),(3,235,5),'Frame')
        for j in range(3):
            box('Key',(g+side*17,y+(j-1)*24,289),(4,15,7),'Diffuser')
    if i==5:
        for z in (7,333):
            box('ParallaxRail',(g-168,-172,z),(10,290,12),'Trim')
        for yy in (-321,-23):
            box('ParallaxSupport',(g-168,yy,170),(6,6,330),'Frame',True)
actors.set_selected_level_actors([])
assert levels.save_current_level()
assert levels.load_level(path)
for i in range(6):
    assert sum(a.actor_has_tag('SpectrumGate'+str(i)) for a in actors.get_all_level_actors())==1
u.log('SPECTRUM_GALLERY_READY')
