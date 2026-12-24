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
        detail_uv = scale(185,-300)
        a = sample(deck,detail_uv,-1150,-300)
        b = sample(assets.load_asset(folder+'T_AgedFloor'),scale(527,120),-1150,120)
    else:
        uv = node('TextureCoordinate',-1660,0)
        # Offset only the seamless enamel. Keep the distinctive corrosion
        # islands registered to each individual physical panel.
        du,dv=[(0.,0.),(.72,.18),(.39,.32),(.13,.73)][int(suffix)]
        offset = node('Constant2Vector',-1670,-230,r=du,g=dv)
        shifted = node('Add',-1420,-240)
        link(uv,shifted,'A')
        link(offset,shifted,'B')
        detail_uv = shifted
        a = sample(paint,detail_uv,-1150,-300)
        b = sample(assets.load_asset(folder+'T_AgedPanel'+suffix),uv,-1150,120)
    mix = node('LinearInterpolate',-800,-160,const_alpha=.23 if floor else [.38,.55,.42,.50][int(suffix)])
    link(a,mix,'A','RGB')
    link(b,mix,'B','RGB')
    colors=[(.56,.61,.63),(.46,.54,.56),(.59,.62,.61),(.50,.57,.60)]
    tint = node('Constant3Vector',-780,-440,constant=u.LinearColor(*((.94,.98,1.) if floor else colors[int(suffix)]),1.))
    base = node('Multiply',-490,-250)
    link(mix,base,'A')
    link(tint,base,'B')
    if not floor:
        # Narrow rolled steel return at panel edges. UV based so it follows
        # each bay and stays put when the transfer camera moves.
        center = node('Subtract',-1370,-940,const_b=.5)
        link(uv,center,'A')
        dist = node('Abs',-1140,-940)
        link(center,dist,'')
        edge = node('Max',-700,-940)
        for i,pin in enumerate(('A','B')):
            channel = node('ComponentMask',-930,-1050+i*210,r=i==0,g=i==1,b=False,a=False)
            link(dist,channel,'')
            link(channel,edge,pin)
        inset = node('Subtract',-490,-940,const_b=.484)
        link(edge,inset,'A')
        fade = node('Multiply',-280,-940,const_b=85.)
        link(inset,fade,'A')
        border = node('Saturate',-60,-940)
        link(fade,border,'')
        framed = node('LinearInterpolate',180,-470)
        link(base,framed,'A')
        link(node('Constant3Vector',-80,-680,constant=u.LinearColor(.065,.094,.106,1.)),framed,'B')
        link(border,framed,'Alpha')
        base = framed
    glow = node('Multiply',-240,20,const_b=.055 if floor else .085)
    link(base,glow,'A')
    # Linear green channel, calibrated against the source PNG histograms.
    bias = node('Subtract',-920,390,const_b=.068 if floor else .63)
    link(a,bias,'A','G')
    gain = node('Multiply',-730,390,const_b=12. if floor else 6.)
    link(bias,gain,'A')
    wear = node('Saturate',-550,390)
    link(gain,wear,'')
    rough = node('LinearInterpolate',-360,290,const_a=.78 if floor else .84,const_b=.42 if floor else .58)
    link(wear,rough,'Alpha')

    # Two short forward differences in the same UV space as the finish.
    slopes = node('AppendVector',-580,820)
    for axis,pin in enumerate(('A','B')):
        y = 690 + axis*370
        delta = node('Constant2Vector',-1700,y,r=(1-axis)/1024.,g=axis/1024.)
        shifted_uv = node('Add',-1470,y)
        link(detail_uv,shifted_uv,'A')
        link(delta,shifted_uv,'B')
        neighbor = sample(deck if floor else paint,shifted_uv,-1230,y)
        diff = node('Subtract',-900,y)
        link(a,diff,'A','G')
        link(neighbor,diff,'B','G')
        link(diff,slopes,pin)
    strength = node('Multiply',-380,820,const_b=3.2 if floor else 1.35)
    link(slopes,strength,'A')
    bounded = node('Clamp',-190,820,min_default=-.23,max_default=.23)
    link(strength,bounded,'')
    xyz = node('AppendVector',10,820)
    link(bounded,xyz,'A')
    link(node('Constant',-170,1030,r=0. if floor else 1.),xyz,'B')
    direction = xyz
    if floor:
        direction = node('Add',210,820)
        link(node('VertexNormalWS',10,1040),direction,'A')
        link(xyz,direction,'B')
    normal = node('Normalize',420,820)
    link(direction,normal,'')
    m.set_editor_property('tangent_space_normal',not floor)
    assert ed.connect_material_property(normal,'',prop.MP_NORMAL)
    for n,p in [(base,prop.MP_BASE_COLOR),(glow,prop.MP_EMISSIVE_COLOR),(rough,prop.MP_ROUGHNESS)]:
        assert ed.connect_material_property(n,'',p)
    ed.recompile_material(m)
    assert assets.save_loaded_asset(m,False)
    u.log('SURFACE_OK '+m.get_name())
for suffix in ['Floor','0','1','2','3']:
    rebuild(suffix)
u.SystemLibrary.execute_console_command(u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world(),'AssetCompilingManager.FinishAllCompilation')
