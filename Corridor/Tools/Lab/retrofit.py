"""Run after map generation with UnrealEditor-Cmd -run=pythonscript -script=<absolute path>."""
import os
import unreal as u

levels = u.get_editor_subsystem(u.LevelEditorSubsystem)
actors = u.get_editor_subsystem(u.EditorActorSubsystem)
assets = u.EditorAssetLibrary
ed = u.MaterialEditingLibrary
tag = 'RetrofitArt'
folder = os.path.join(u.Paths.project_dir(), 'Tools/Lab')

def finish(name, color, glow):
    path = '/Game/Lab/M_' + name
    if assets.does_asset_exist(path):
        return assets.load_asset(path)
    m = u.AssetToolsHelpers.get_asset_tools().create_asset('M_'+name, '/Game/Lab', u.Material, u.MaterialFactoryNew())
    def node(cls, x, y, **props):
        n = ed.create_material_expression(m, cls, x, y)
        for key, value in props.items():
            n.set_editor_property(key, value)
        return n
    tint = node(u.MaterialExpressionConstant3Vector,-800,-240,constant=u.LinearColor(*color,1))
    wear = node(u.MaterialExpressionTextureSample,-800,0,texture=assets.load_asset('/Game/Lab/T_AgedPanel3'))
    base = node(u.MaterialExpressionMultiply,-430,-160)
    light = node(u.MaterialExpressionMultiply,-200,100,const_b=glow)
    assert ed.connect_material_expressions(tint,'',base,'A')
    assert ed.connect_material_expressions(wear,'RGB',base,'B')
    assert ed.connect_material_expressions(base,'',light,'A')
    prop = u.MaterialProperty
    assert ed.connect_material_property(base,'',prop.MP_BASE_COLOR)
    assert ed.connect_material_property(light,'',prop.MP_EMISSIVE_COLOR)
    assert ed.connect_material_property(node(u.MaterialExpressionConstant,-230,270,r=.73),'',prop.MP_ROUGHNESS)
    ed.recompile_material(m)
    assert assets.save_loaded_asset(m,False)
    return m

mats = {k:assets.load_asset('/Game/Lab/M_Lab'+v) for k,v in
        dict(dark='Recess',steel='SatinSteel',ivory='Worn2',rim='Frame').items()}
mats.update(rust=finish('Oxide',(.38,.112,.035),.24),
            amber=finish('AgedAmber',(1,.36,.045),1.65),
            teal=finish('Verdigris',(.09,.68,.64),1.3))
meshes = {k:assets.load_asset('/Engine/BasicShapes/'+k) for k in ['Cube','Cylinder']}
assert all(mats.values()) and all(meshes.values())

def box(name,p,d,material,rot=None):
    assert min(d)>0
    a = actors.spawn_actor_from_class(u.StaticMeshActor,u.Vector(*p),rot or u.Rotator())
    a.set_actor_label('Retrofit_'+name)
    a.set_editor_property('tags',[tag])
    c = a.static_mesh_component
    c.set_static_mesh(meshes['Cylinder' if rot is not None else 'Cube'])
    c.set_material(0,mats[material])
    c.set_collision_profile_name('NoCollision')
    c.set_cast_shadow(False)
    a.set_actor_scale3d(u.Vector(*(s/100 for s in d)))

def trunk(start,end,y,z):
    for i,(offset,d,m) in enumerate([(0,8,'steel'),(-10,4,'rust')]):
        box('Pipe',((start+end)/2,y,z+offset),(d,d,end-start),m,u.Rotator(pitch=90))
        for j,x in enumerate(range(start+32,end-10,245)):
            box('Coupling',(x,y,z+offset),(d+2,d+2,7),'dark',u.Rotator(pitch=90))
            box('Band',(x+2,y,z+offset),(d+2.4,d+2.4,1.1),'rim' if j%3 else 'rust',u.Rotator(pitch=90))
            if not i:
                box('Saddle',(x,y+(5 if y>0 else -5),z-4),(5,9,22),'steel')

def service(x,y,z,side):
    def part(name,dx,depth,dz,size,m):
        box(name,(x+dx,y-side*depth,z+dz),size,m)
    part('Gasket',0,1,0,(66,2,82),'dark')
    part('Cover',0,3,0,(63,3,79),'ivory')
    part('Grille',-7,4.6,6,(39,1,45),'dark')
    for j in range(10):
        part('Louver',-7,5.6,25-j*4.2,(37,2,1.7),'steel' if j!=8 else 'rust')
    part('Bus',21,5,0,(9,2,73),'steel')
    part('Latch',21,6.5,-10,(5,2,16),'dark')
    for j in range(3):
        part('LED',21,6.2,28-j*4,(5,1,1.4),['teal','dark','amber'][j])
    for dx in [-28,28]:
        for dz in [-36,36]:
            box('Fastener',(x+dx,y-side*4.6,z+dz),(2,2,1),'dark',u.Rotator(roll=90))
    for j in range(5):
        part('Stencil',-23+j*5,4.7,-29,(3,.6,6),'rust')

def lab():
    for module in ['door_detail','light_detail']:
        path = os.path.join(folder,module+'.py')
        ns = {}
        with open(path,encoding='utf-8-sig') as f:
            exec(compile(f.read(),path,'exec'),ns)
        ns['build'](box)
    for side in [-1,1]:
        for start,end in [(-98,1890),(1910,3898)]:
            trunk(start,end,side*140,280)
    service(525,-149.6,147,-1)
    service(2775,149.6,147,1)

def guard():
    trunk(1,384,140,278)
    trunk(416,1198,140,278)
    service(730,150,143,1)
    for x in [945,1015,1085,1155]:
        for d,depth,m in [(50,3,'steel'),(44,4,'rust'),(42,5,'dark')]:
            box('Aperture',(x,-792,112),(d,d,depth),m,u.Rotator(roll=90))
        box('Slit',(x,-789,112),(35,1,8),'teal')
        for s in [-1,1]:
            for j in range(3):
                box('Fin',(x,-789,112+s*(8+4*j)),(30-j*6,2,2),'rim')

def hall():
    for side in [-1,1]:
        trunk(1,2399,side*882,358)
        for x in [450,1350,2250]:
            service(x,side*900,175,side)

def reflection():
    trunk(1,799,-290,270)
    service(700,-300,152,-1)

for level,build in [('LabCorridor',lab),('Guard',guard),('Hall',hall),('Reflection',reflection)]:
    path = '/Game/Maps/L_'+level
    assert levels.load_level(path)
    def details():
        return [a for a in actors.get_all_level_actors() if a.actor_has_tag(tag)]
    for a in details():
        assert actors.destroy_actor(a)
    def gameplay():
        return sorted((a.get_actor_label(),str(a.tags)) for a in actors.get_all_level_actors() if a.tags and not a.actor_has_tag(tag))
    before = gameplay()
    build()
    count = len(details())
    actors.set_selected_level_actors([])
    assert count and levels.save_current_level()
    assert levels.load_level(path)
    assert gameplay()==before and len(details())==count
    assert all(str(a.static_mesh_component.get_collision_profile_name())=='NoCollision' for a in details())
    u.log('ART_VERIFIED '+level+' '+str(count))
