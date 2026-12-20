"""Import the actual -LabPlate game view, without any HUD or live second camera."""
import os
import unreal as u
assets=u.EditorAssetLibrary
tools=u.AssetToolsHelpers.get_asset_tools()
ed=u.MaterialEditingLibrary
folder='/Game/Intro'
def setp(obj,**props):
    for k,v in props.items(): obj.set_editor_property(k,v)
    return obj
src=os.path.abspath(os.path.join(u.Paths.project_dir(),'Tools/Intro/T_LabArrival.png'))
if not assets.does_asset_exist(folder+'/T_LabArrival'):
    task=setp(u.AssetImportTask(),filename=src,destination_path=folder,automated=True,save=True)
    tools.import_asset_tasks([task])
tex=assets.load_asset(folder+'/T_LabArrival')
assert tex
name='M_ArrivalGlow'
if not assets.does_asset_exist(folder+'/'+name):
    m=tools.create_asset(name,folder,u.Material,u.MaterialFactoryNew())
    setp(m,shading_model=u.MaterialShadingModel.MSM_UNLIT,two_sided=True)
    def node(kind,x,y,**args):
        return setp(ed.create_material_expression(m,getattr(u,'MaterialExpression'+kind),x,y),**args)
    def wire(a,out,b,pin):
        assert ed.connect_material_expressions(a,out,b,pin)
    vc=node('VertexColor',-820,180)
    t=node('TextureSample',-820,-180,texture=tex)
    photo=node('Multiply',-480,-140)
    rim=node('Multiply',-480,250,const_b=3.)
    light=node('Add',-300,140)
    final=node('Add',-120,-40)
    wire(t,'RGB',photo,'A')
    wire(vc,'R',photo,'B')
    wire(vc,'B',rim,'A')
    wire(vc,'G',light,'A')
    wire(rim,'',light,'B')
    wire(photo,'',final,'A')
    wire(light,'',final,'B')
    assert ed.connect_material_property(final,'',u.MaterialProperty.MP_EMISSIVE_COLOR)
else:
    m=assets.load_asset(folder+'/'+name)
    vc=ed.get_material_property_input_node(m,u.MaterialProperty.MP_EMISSIVE_COLOR)
    seen=set()
    def vertex(n):
        if n in seen: return None
        seen.add(n)
        if isinstance(n,u.MaterialExpressionVertexColor): return n
        for upstream in ed.get_inputs_for_material_expression(m,n):
            if upstream:
                result=vertex(upstream)
                if result: return result
        return None
    vc=vertex(vc)
    assert vc
m.modify()
setp(m,blend_mode=u.BlendMode.BLEND_TRANSLUCENT)
assert ed.connect_material_property(vc,'A',u.MaterialProperty.MP_OPACITY)
ed.recompile_material(m)
assert assets.save_loaded_asset(m,False)
u.log('ARRIVAL_GLOW_READY')
