"""Build the standalone lab level with UE 5.8's Python script commandlet."""
import unreal as u
import os
level='/Game/Maps/L_LabCorridor'
folder='/Game/Lab'
assets=u.EditorAssetLibrary
ed=u.MaterialEditingLibrary
actors=u.get_editor_subsystem(u.EditorActorSubsystem)
levels=u.get_editor_subsystem(u.LevelEditorSubsystem)
tools=u.AssetToolsHelpers.get_asset_tools()
prop=u.MaterialProperty
def setp(o,**props):
    for key,value in props.items():
        o.set_editor_property(key,value)
    return o
if not assets.does_asset_exist(folder+'/T_LabSatin'):
    task=setp(u.AssetImportTask(),filename=os.path.abspath(os.path.join(u.Paths.project_dir(),'Tools/Lab/T_LabSatin.tga')),destination_path=folder,automated=True,save=True)
    tools.import_asset_tasks([task])
tex=assets.load_asset(folder+'/T_LabSatin')
assert tex
def worn_texture(name):
    if not assets.does_asset_exist(folder+'/'+name):
        src=os.path.abspath(os.path.join(u.Paths.project_dir(),'Tools/Lab',name+'.tga'))
        task=setp(u.AssetImportTask(),filename=src,destination_path=folder,automated=True,save=True)
        tools.import_asset_tasks([task])
    return assets.load_asset(folder+'/'+name)
def overlay(name,image):
    if assets.does_asset_exist(folder+'/'+name): return
    m=tools.create_asset(name,folder,u.Material,u.MaterialFactoryNew())
    setp(m,shading_model=u.MaterialShadingModel.MSM_UNLIT,two_sided=True)
    if image:
        node=ed.create_material_expression(m,u.MaterialExpressionTextureSampleParameter2D,-320,0)
        setp(node,parameter_name='Snapshot',texture=tex)
    else:
        node=ed.create_material_expression(m,u.MaterialExpressionVertexColor,-320,0)
    assert ed.connect_material_property(node,'RGB' if image else '',prop.MP_EMISSIVE_COLOR)
    ed.recompile_material(m)
    assert assets.save_loaded_asset(m,False)
overlay('M_TutorialImage',True)
overlay('M_TutorialColor',False)
def material(name,color,fill,rough=0.55,tiles=0,surface=None):
    path=folder+'/M_Lab'+name
    if assets.does_asset_exist(path):
        return assets.load_asset(path)
    m=tools.create_asset('M_Lab'+name,folder,u.Material,u.MaterialFactoryNew())
    def node(kind,x,y,**kw):
        return setp(ed.create_material_expression(m,getattr(u,'MaterialExpression'+kind),x,y),**kw)
    def connect(src,dst,pin,out=''):
        assert ed.connect_material_expressions(src,out,dst,pin)
    rgb=node('Constant3Vector',-750,-230,constant=u.LinearColor(*color,1))
    base=rgb
    if tiles:
        uv=node('TextureCoordinate',-1150,0,u_tiling=float(tiles),v_tiling=float(1 if tiles>1 else tiles))
        sample=node('TextureSample',-860,0,texture=surface or tex)
        connect(uv,sample,'UVs')
        base=node('Multiply',-485,-130)
        connect(rgb,base,'A')
        connect(sample,base,'B','RGB')
    if name=='Diffuser':
        setp(m,shading_model=u.MaterialShadingModel.MSM_UNLIT)
    else:
        assert ed.connect_material_property(base,'',prop.MP_BASE_COLOR)
        assert ed.connect_material_property(node('Constant',-240,180,r=rough),'',prop.MP_ROUGHNESS)
    ambient=node('Multiply',-235,310,const_b=fill)
    connect(base,ambient,'A')
    assert ed.connect_material_property(ambient,'',prop.MP_EMISSIVE_COLOR)
    ed.recompile_material(m)
    assert assets.save_loaded_asset(m,False)
    return m
panels=[material('Worn'+str(i),(.73,.76,.73),.14,.82,1,worn_texture('T_AgedPanel'+str(i))) for i in range(4)]
wall=panels[0]
floor=material('WornFloor',(.54,.57,.58),.11,.66,12,worn_texture('T_AgedFloor'))
top=material('WornTop',(.45,.46,.44),.27,.82,12,worn_texture('T_AgedPanel1'))
dead=material('Off',(.17,.18,.16),.14,.86)
gap=material('Recess',(.069,.082,.10),.34,.58)
trim=material('Trim',(.28,.32,.36),.34,.46)
lamp=material('Diffuser',(.97,.99,1.),4.)
def clear_glass():
    name='M_LabClearGlass'
    if assets.does_asset_exist(folder+'/'+name):
        return assets.load_asset(folder+'/'+name)
    m=tools.create_asset(name,folder,u.Material,u.MaterialFactoryNew())
    setp(m,blend_mode=u.BlendMode.BLEND_TRANSLUCENT,shading_model=u.MaterialShadingModel.MSM_UNLIT)
    # Soft grazing reflection without scene captures, refraction or ray tracing.
    tint=setp(ed.create_material_expression(m,u.MaterialExpressionConstant3Vector,-340,0),
              constant=u.LinearColor(.36,.51,.59,1))
    alpha=setp(ed.create_material_expression(m,u.MaterialExpressionFresnel,-340,240),
               exponent=4.,base_reflect_fraction=.17)
    assert ed.connect_material_property(tint,'',prop.MP_EMISSIVE_COLOR)
    assert ed.connect_material_property(alpha,'',prop.MP_OPACITY)
    ed.recompile_material(m)
    assert assets.save_loaded_asset(m,False)
    return m
glass=clear_glass()
rail=material('Frame',(.55,.59,.63),.43,.4)
cube=assets.load_asset('/Engine/BasicShapes/Cube')
if assets.does_asset_exist(level):
    assert levels.load_level(level)
    for a in actors.get_all_level_actors():
        if a.get_actor_label().startswith('Lab_'):
            assert actors.destroy_actor(a)
else:
    assert levels.new_level(level)
def spawn(cls,name,pos,rot=None):
    a=actors.spawn_actor_from_class(cls,u.Vector(*pos),rot or u.Rotator())
    a.set_actor_label('Lab_'+name)
    return a
def box(name,pos,size,mat,block=False):
    a=spawn(u.StaticMeshActor,name,pos)
    c=a.static_mesh_component
    c.set_static_mesh(cube)
    c.set_material(0,mat)
    c.set_collision_profile_name('BlockAll' if block else 'NoCollision')
    c.set_cast_shadow(block)
    a.set_actor_scale3d(u.Vector(*(d/100 for d in size)))
    return a
box('Floor',(1900,0,-10),(4040,340,20),floor,True)
box('Ceiling',(1900,0,310),(4040,340,20),top,True)
for side,k in [('Left',-1),('Right',1)]:
    box(side,(1900,k*160,150),(4000,20,300),gap,True)
    for i in range(16):
        box(side+'_Panel_%02d'%i,(25+i*250,k*149.8,147.5),(249.35,.4,275),panels[([0,2,3,1,3,0,1,2,0,1,3,0,2,1,0,3][i]+(1 if k>0 else 0))%4])
    box(side+'_Base',(1900,k*149.85,4.5),(4000,.3,9),trim)
    box(side+'_Upper',(1900,k*149.8,293),(4000,.4,14),wall)
for side,x,k in [('StartWall',-100,-1),('EndWall',3900,1)]:
    box(side,(x+k*10,0,150),(20,340,300),gap,True)
    for i,(y,w) in enumerate([(-112.5,74.5),(0,149.3),(112.5,74.5)]):
        box(side+'_Panel_%02d'%i,(x-k*.2,y,147.5),(.4,w,275),wall)
    box(side+'_Base',(x-k*.15,0,4.5),(.3,300,9),trim)
    box(side+'_Upper',(x-k*.2,0,293),(.4,300,14),wall)
for i in range(10):
    x=100+i*400
    box('Frame_%02d'%i,(x,0,298.8),(92,166,2.4),trim)
    box('Diffuser_%02d'%i,(x,0,297.4),(86,160,.6),dead if i in (2,6,9) else lamp)
    if i in (2,6,9): continue
    a=spawn(u.RectLight,'Light_%02d'%i,(x,0,295),u.Rotator(pitch=-90))
    c=a.get_component_by_class(u.RectLightComponent)
    c.set_mobility(u.ComponentMobility.MOVABLE)
    setp(c,intensity_units=u.LightUnits.CANDELAS,source_width=150.,source_height=80.,attenuation_radius=540.,cast_shadows=True)
    c.set_light_color(u.LinearColor(.80,.94,1.,1.) if i%2 else u.LinearColor(1.,.94,.83,1.))
    c.set_intensity(11. if i in (1,5,8) else 17.)
# The 20 m mark is the midplane of the divider. The leaf swings into +X.
for side,k in [('Left',-1),('Right',1)]:
    box('Divider_'+side,(1900,k*109,150),(18,82,300),wall,True)
    box('Jamb_'+side,(1900,k*65.5,120.5),(20,5,241),rail,True)
    box('Seal_'+side,(1900,k*62.25,120.5),(10,1.5,241),trim,True)
    for j,d in enumerate([-1,1]):
        box('Skirt_'+side+str(j),(1900+d*9.2,k*109,4.5),(.4,82,9),trim)
box('Lintel',(1900,0,273.5),(18,136,53),wall,True)
box('Header',(1900,0,244),(20,136,6),rail,True)
door=spawn(u.LabGlassDoor,'GlassDoor',(1900,0,0))
parts=door.get_components_by_class(u.StaticMeshComponent)
assert len(parts)==5
for part in parts:
    part.set_material(0,glass if part.get_name()=='Pane' else rail)
assert door.is_locked()
spawn(u.PlayerStart,'Spawn',(0,0,100))
pp=spawn(u.PostProcessVolume,'Exposure',(900,0,150))
setp(pp,unbound=True)
settings=pp.get_editor_property('settings')
for key,value in [('vignette_intensity',.12),('auto_exposure_min_brightness',0.),('auto_exposure_max_brightness',0.),('auto_exposure_bias',0.)]:
    settings.set_editor_property('override_'+key,True)
    settings.set_editor_property(key,value)
setp(pp,settings=settings)
u.SystemLibrary.execute_console_command(u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world(),'AssetCompilingManager.FinishAllCompilation')
actors.set_selected_level_actors([])
assert levels.save_current_level()
# The exit installer also works on older lab maps without regenerating the lab.
exit_script=os.path.abspath(os.path.join(u.Paths.project_dir(),'Tools/Lab/rotation_exit.py'))
with open(exit_script,encoding='utf8') as source:
    exec(compile(source.read(),exit_script,'exec'),{'__name__':'rotation_exit'})
u.log('CHECK_SAVED '+level)
