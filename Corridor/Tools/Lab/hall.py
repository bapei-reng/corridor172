"""UE editor commandlet. Generate only levels which do not yet exist."""
import unreal as u
levels=u.get_editor_subsystem(u.LevelEditorSubsystem)
actors=u.get_editor_subsystem(u.EditorActorSubsystem)
assets=u.EditorAssetLibrary
cube=assets.load_asset('/Engine/BasicShapes/Cube')
def spawn(cls,name,p,rot=u.Rotator()):
    a=actors.spawn_actor_from_class(cls,u.Vector(*p),rot)
    a.set_actor_label(name)
    return a

def box(name,p,d,mat='SatinSteel',solid=True,tag=None):
    a=spawn(u.StaticMeshActor,name,p)
    c=a.static_mesh_component
    if tag:
        c.set_mobility(u.ComponentMobility.MOVABLE)
        a.set_editor_property('tags',[tag])
    c.set_static_mesh(cube)
    m=assets.load_asset('/Game/Lab/M_Lab'+mat)
    assert m
    c.set_material(0,m)
    c.set_collision_profile_name(('BlockAllDynamic' if tag else 'BlockAll') if solid else 'NoCollision')
    c.set_cast_shadow(solid)
    a.set_actor_scale3d(u.Vector(*(v/100 for v in d)))
    return a

def lamp(x,y,h,r):
    box('Housing',(x,y,h-4),(158,74,8),'Recess',False)
    box('Light',(x,y,h-9),(148,64,2),'Diffuser',False)
    a=spawn(u.RectLight,'Softbox',(x,y,h-13),u.Rotator(pitch=-90))
    c=a.get_component_by_class(u.RectLightComponent)
    c.set_mobility(u.ComponentMobility.MOVABLE)
    for prop,val in [('intensity_units',u.LightUnits.CANDELAS),('source_width',140.),('source_height',60.),('attenuation_radius',r),('cast_shadows',False)]:
        c.set_editor_property(prop,val)
    c.set_light_color(u.LinearColor(.72,.86,1.,1.))
    c.set_intensity(22.*(h/300)**2)

def generate(name,setup):
    path='/Game/Maps/'+name
    if assets.does_asset_exist(path): return
    assert levels.new_level(path)
    setup()
    pp=spawn(u.PostProcessVolume,'Exposure',(0,0,150))
    pp.set_editor_property('unbound',True)
    settings=pp.get_editor_property('settings')
    for key,value in [('vignette_intensity',.12),('auto_exposure_min_brightness',0.),('auto_exposure_max_brightness',0.),('auto_exposure_bias',0.)]:
        settings.set_editor_property('override_'+key,True)
        settings.set_editor_property(key,value)
    pp.set_editor_property('settings',settings)
    actors.set_selected_level_actors([])
    assert levels.save_current_level()

def hall():
    spawn(u.PlayerStart,'Arrival',(155,125,100))
    box('Deck',(1200,0,-10),(2400,1800,20),'Floor')
    box('Roof',(1200,0,1010),(2400,1800,20),'Ceiling')
    for side in [-1,1]:
        for i in range(8):
            x=150+300*i
            box('Wall',(x,910*side,500),(300,20,1000))
            box('Rib',(x-145,896*side,500),(14,8,1000),'Trim',False)
            box('Belt',(x,892*side,89),(300,6,3),'Guide',False)
        box('GateSide',(2410,500*side,500),(20,800,1000))
        box('GateLight',(2398,105*side,135),(4,5,270),'Guide',False)
        for i in range(4):
            lamp(300+i*600,410*side,1000,1670.)
        for y in [260,268,850]:
            box('Inlay',(1200,side*y,.25),(2398,3,.5),'Trim',False)
    for x in range(300,2400,300):
        box('Truss',(x,0,968),(25,1798,48),'Recess',False)
        box('Joint',(x,0,.12),(2,1798,.24),'Trim',False)
    box('Rear',(-10,0,500),(20,1800,1000))
    box('Lintel',(2410,0,635),(20,200,730))
    box('Lock',(2408,0,135),(16,200,270),'Frame',True,'HallExit')
    box('Landing',(2510,0,-10),(220,200,20),'Floor')
    for y in [-110,110]:
        box('Return',(2510,y,135),(220,20,270))
    box('Cap',(2630,0,135),(20,200,270),'Diffuser')
    box('Canopy',(2510,0,280),(220,200,20),'Ceiling')
    box('Lookout',(510,-680,135),(220,250,270),'Trim')
    for y in [-802,-558]:
        box('Strip',(510,y,271),(220,4,2),'Guide',False)
    for x in [435,585]:
        box('Mark',(x,-680,270.5),(4,145,1),'Guide',False)
    for y in [-752,-608]:
        box('Mark',(510,y,270.5),(150,4,1),'Guide',False)
    for x,y,d in [(1170,-680,48),(970,-680,60),(770,-680,70),(880,600,100),(1450,420,75),(1800,-370,55)]:
        box('Rescale',(x,y,d/2),(d,d,d),'Frame',True,'HallBlock')
        for side in [-1,1]:
            box('Socket',(x,y+side*55,.45),(110,3,.9),'Guide',False)

def guard():
    spawn(u.PlayerStart,'Arrival',(120,0,100))
    for x,y,w,d in [(600,0,1200,300),(1050,-475,300,650)]:
        box('Floor',(x,y,-10),(w,d,20),'Floor')
        box('Ceiling',(x,y,310),(w,d,20),'Ceiling')
    for x,y,w,d in [(-10,0,20,300),(600,160,1200,20),(450,-160,900,20),(890,-475,20,650),(1210,-325,20,950),(1050,-810,300,20)]:
        box('Panel',(x,y,150),(w,d,300))
        box('Trim',(x,y,13),(w+4,d+4,26),'Trim',False)
        box('Trace',(x,y,27),(w+6,d+6,2),'Guide',False)
    for x,y in [(170,0),(610,0),(1050,0),(1050,-340),(1050,-675)]:
        lamp(x,y,300,600.)
    for y in [-117,117]:
        box('Jamb',(400,y,150),(30,66,300),'Trim')
    box('Lintel',(400,0,270),(30,168,60),'Trim')
    for i in range(6):
        for j in range(4):
            box('Fracture',(400,-70+i*28,30+j*60),(15,27.8,59.8),'Frame' if (i+j)%2 else 'Trim',True,'BreakDoor')
    for x in [945,1015,1085,1155]:
        box('Emitter',(x,-796,112),(54,8,54),'Recess',False)
        box('Core',(x,-791,112),(35,2,9),'Diffuser',False)

generate('L_Hall',hall)
generate('L_Guard',guard)
