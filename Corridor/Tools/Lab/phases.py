"""Build the three independent phase levels using approved source art."""
import unreal as u
import os
levels=u.get_editor_subsystem(u.LevelEditorSubsystem)
actors=u.get_editor_subsystem(u.EditorActorSubsystem)
assets=u.EditorAssetLibrary
tools=u.AssetToolsHelpers.get_asset_tools()
folder='/Game/Lab/Phase'
art=os.path.abspath(os.path.join(u.Paths.project_dir(),'Tools/Art'))

def imported(name,ext):
    path=folder+'/'+name+('/StaticMeshes/'+name if ext=='glb' else '')
    if not assets.does_asset_exist(path):
        task=u.AssetImportTask()
        task.filename=os.path.join(art,name+'.'+ext)
        assert os.path.isfile(task.filename),name
        task.destination_path=folder
        task.automated=True
        task.save=True
        tools.import_asset_tasks([task])
    obj=assets.load_asset(path)
    assert obj,path
    return obj

def panel():
    texture=imported('T_PhasePanel','png')
    if assets.does_asset_exist(folder+'/M_Phase'):return assets.load_asset(folder+'/M_Phase')
    m=tools.create_asset('M_Phase',folder,u.Material,u.MaterialFactoryNew())
    ed=u.MaterialEditingLibrary
    tex=ed.create_material_expression(m,u.MaterialExpressionTextureSample,-400,0)
    tex.set_editor_property('texture',texture)
    assert ed.connect_material_property(tex,'RGB',u.MaterialProperty.MP_BASE_COLOR)
    for y,r,slot in [(270,.48,u.MaterialProperty.MP_ROUGHNESS),(400,.45,u.MaterialProperty.MP_METALLIC)]:
        val=ed.create_material_expression(m,u.MaterialExpressionConstant,-350,y)
        val.set_editor_property('r',r)
        assert ed.connect_material_property(val,'',slot)
    ed.recompile_material(m)
    assert assets.save_loaded_asset(m,False)
    return m

base=os.path.join(u.Paths.project_dir(),'Tools/Lab/hall.py')
with open(base,encoding='utf-8-sig') as f:
    exec(f.read().split('def hall():')[0])
finish=panel()
def skin(name,p,d):
    a=box(name,p,d,'Trim',False)
    a.static_mesh_component.set_material(0,finish)

def feature(asset,x,y,z,size,angle):
    a=spawn(u.StaticMeshActor,'Station_'+asset.get_name(),(x,y,z),u.Rotator(yaw=angle))
    c=a.static_mesh_component
    c.set_static_mesh(asset)
    c.set_collision_profile_name('NoCollision')
    c.set_cast_shadow(True)
    b=asset.get_bounds()
    scale=size/(2*max(b.box_extent.x,b.box_extent.y,b.box_extent.z))
    a.set_actor_scale3d(u.Vector(scale,scale,scale))
    a.set_actor_location(u.Vector(x,y,z+(b.box_extent.z-b.origin.z)*scale),False,False)
    u.log('PHASE_ART '+asset.get_name()+' '+str(b.box_extent))

def chamber(n,model):
    bridge=n==3
    z=233 if bridge else 0
    h=z+(600 if bridge else 430)
    end=2350 if bridge else 1300
    w=620
    if n==1:
        spawn(u.PlayerStart,'Arrival',(135,-440,100),u.Rotator(pitch=2,yaw=42))
    else:
        spawn(u.PlayerStart,'Arrival',(135,0,z+100))
    box('Rear',(-10,0,h/2-300),(20,w*2,h+600))
    box('Roof',(end/2,0,h+10),(end,w*2,20),'Ceiling')
    for side in [-1,1]:
        box('Side',(end/2,(w+10)*side,h/2-300),(end,20,h+600),'SatinSteel')
        for x in range(100,end,200):
            skin('Cassette',(x,(w-1)*side,z+180),(192,4,325))
            box('Fin',(x+96,(w-5)*side,z+189),(7,14,377),'Recess',False)
            box('Beacon',(x+96,(w-13)*side,z+191),(3,3,146),'Guide',False)
        for height in [z+45,h-32]:
            box('Conduit',(end/2,(w-18)*side,height),(end,22,18),'Trim',False)
            box('Rail',(end/2,(w-31)*side,height),(end,4,2),'Guide',False)
        for x in range(300,end,580):
            lamp(x,side*315,h,1130.)
            box('Girder',(x+140,0,h-18),(19,w*2,36),'Recess',False)
    for x,length in ([(205,410),(2045,610)] if bridge else [(650,1300)]):
        box('Deck',(x,0,z-16),(length,w*2,32),'WornFloor')
        for y in [-223,223]:
            box('Inset',(x,y,z+.2),(length,9,.4),'Trim',False)
            box('Guide',(x,y,z+.5),(length,2,.3),'Guide',False)
    for s in [-1,1]:
        for t in [-1,1]:
            for x,y,a,b in [(38,54,34,4),(54,38,4,34)]:
                box('Focus',(314+s*x,t*y,z+.9),(a,b,1),'Guide',False)
    for i in range(n):
        box('Index',(314,(i-(n-1)/2)*12,z+.9),(28,5,1),'Guide',False)
    if bridge:
        for side in [-1,1]:
            box('WingBase',(505,side*415,z-16),(190,410,32),'WornFloor')
        box('Basin',(1170,0,-540),(1140,1240,20),'Recess')
        box('Terminus',(end+10,0,z+240),(20,1240,660))
        for i in range(5):
            skin('Vault',(end-2,(i-2)*230,z+185),(5,220,370))
        for j,(x,length,k) in enumerate([(700,200,.82),(900,200,1.10),(1370,740,1)]):
            pos=(300+(x-300)*k,0,395*(1-k)-12) if j<2 else (1370,0,-390)
            box('Span',pos,(length*k,270*k,24),'Frame',False,'Span'+str(j))
        for x in [395,1755]:
            for y in [-355,355]:
                box('Lip',(x,y,z+1),(10,428,2),'Guide',False)
        for x in [770,1150,1530]:
            for y in [-505,505]:
                skin('Shaft',(x,y,-115),(105,105,760))
                box('Signal',(x,y*.88,-110),(4,4,650),'Guide',False)
        for y in [-310,310]:
            feature(model,418,y,z,205,90)
        for y in [-135,135]:
            box('Goal',(2180,y,z+128),(30,28,256),'Recess',True)
            box('GoalTrace',(2163,y,z+128),(5,14,255),'Guide',False)
        box('GoalLight',(2180,0,z+260),(30,301,10),'Diffuser',False)
        return
    # A side exit keeps the light table and its silhouettes unobstructed.
    box('Front',(1310,0,215),(20,1240,430),'Trim')
    for i in range(5):
        skin('Backing',(1296,(i-2)*245,201),(6,238,395))
    for y,d in [(-547.5,145),(157.5,925)]:
        box('Partition',(1160,y,215),(20,d,430),'SatinSteel')
        skin('Inset',(1148,y,205),(5,d-8,405))
    box('Header',(1160,-390,340),(20,170,180),'Trim')
    box('Shutter',(1160,-390,125),(18,170,250),'Worn2',True,'PhaseGate')
    for y in [-480,-300]:
        box('Rail',(1144,y,125),(6,6,250),'Guide',False)
    box('Beacon',(1145,-390,259),(6,180,5),'Diffuser',False)
    box('ArrivalLight',(1291,-390,126),(6,173,252),'Diffuser',False)
    box('Plinth',(1000,-208,32),(172,142,64),'Recess')
    box('Trim',(1000,-208,65),(175,145,3),'Guide',False)
    feature(model,1000,-208,67,151,90)
    if n==2:
        skin('Switchboard',(945,85,168),(40,426,321))
        for i in [-1,1]:
            box('Terminal',(920,85+i*212,167),(5,5,318),'Guide',False)
    else:
        for side in [-1,1]:
            box('Support',(1080,45+side*178,173),(24,16,346),'Trim')
            box('Strip',(1066,45+side*178,173),(4,6,312),'Guide',False)

for i,(name,file) in enumerate([('L_NegativeSpace','Iris'),('L_Sequence','Relay'),('L_ImpossibleBridge','Winch')],1):
    model=imported('SM_'+file,'glb')
    generate(name,lambda: chamber(i,model))
    u.log('PHASE_READY '+name)

