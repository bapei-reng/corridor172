"""UE 5.8 Python commandlet. Run after build_lab. No map edits."""
import os
import unreal as u
assets = u.EditorAssetLibrary
ed = u.MaterialEditingLibrary
prop = u.MaterialProperty
folder = '/Game/Lab/'
def texture(name):
    if not assets.does_asset_exist(folder+name):
        t = u.AssetImportTask()
        t.filename = os.path.abspath(os.path.join(u.Paths.project_dir(),'Tools/Art',name+'.png'))
        t.destination_path = '/Game/Lab'
        t.automated = True
        u.AssetToolsHelpers.get_asset_tools().import_asset_tasks([t])
    tex = assets.load_asset(folder+name)
    assert tex
    tex.modify()
    tex.set_editor_property('power_of_two_mode',u.TexturePowerOfTwoSetting.STRETCH_TO_POWER_OF_TWO)
    tex.set_editor_property('mip_gen_settings',u.TextureMipGenSettings.TMGS_FROM_TEXTURE_GROUP)
    assert assets.save_loaded_asset(tex,False)
    return tex

deck = texture('T_DeckWear')
paint = texture('T_ChippedEnamel')
def rebuild(suffix):
    floor = suffix == 'Floor'
    m = assets.load_asset(folder+'M_LabWorn'+suffix)
    m.modify()
    ed.delete_all_material_expressions(m)
    def node(kind,x,y,**props):
        n = ed.create_material_expression(m,getattr(u,'MaterialExpression'+kind),x,y)
        for k,v in props.items():
            n.set_editor_property(k,v)
        return n
    def link(src,dst,pin,out=''):
        assert ed.connect_material_expressions(src,out,dst,pin)
    def sample(tex,uv,x,y):
        s = node('TextureSample',x,y,texture=tex)
        link(uv,s,'UVs')
        return s
    if floor:
        pos = node('WorldPosition',-1900,0)
        xy = node('ComponentMask',-1670,0,r=True,g=True,b=False,a=False)
        link(pos,xy,'')
        def scale(size,y):
            n = node('Multiply',-1450,y,const_b=1./size)
            link(xy,n,'A')
            return n
        a = sample(deck,scale(185,-300),-1150,-300)
        b = sample(assets.load_asset(folder+'T_AgedFloor'),scale(527,120),-1150,120)
    else:
        uv = node('TextureCoordinate',-1660,0)
        offset = node('Constant2Vector',-1670,-230,r=.39 if suffix=='2' else 0.,g=.32 if suffix=='2' else 0.)
        shifted = node('Add',-1420,-240)
        link(uv,shifted,'A')
        link(offset,shifted,'B')
        a = sample(paint,shifted,-1150,-300)
        b = sample(assets.load_asset(folder+'T_AgedPanel'+suffix),uv,-1150,120)
    mix = node('LinearInterpolate',-800,-160,const_alpha=.23 if floor else .32)
    link(a,mix,'A','RGB')
    link(b,mix,'B','RGB')
    tint = node('Constant3Vector',-780,-440,constant=u.LinearColor(*((.94,.98,1.) if floor else (.54,.60,.65)),1.))
    base = node('Multiply',-490,-250)
    link(mix,base,'A')
    link(tint,base,'B')
    glow = node('Multiply',-240,20,const_b=.11 if floor else .14)
    link(base,glow,'A')
    rough = node('LinearInterpolate',-360,290,const_a=.79 if floor else .91,const_b=.32 if floor else .64)
    link(a,rough,'Alpha','G')
    for n,p in [(base,prop.MP_BASE_COLOR),(glow,prop.MP_EMISSIVE_COLOR),(rough,prop.MP_ROUGHNESS)]:
        assert ed.connect_material_property(n,'',p)
    ed.recompile_material(m)
    assert assets.save_loaded_asset(m,False)
    u.log('SURFACE_OK '+m.get_name())
for suffix in ['Floor','0','2']:
    rebuild(suffix)
u.SystemLibrary.execute_console_command(u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world(),'AssetCompilingManager.FinishAllCompilation')
