"""Build the opt-in rectification test map and GPU inverse warp. Never edit gameplay maps."""
import unreal as u

assets = u.EditorAssetLibrary
edit = u.MaterialEditingLibrary
folder = '/Game/Lab'
name = 'M_CircuitRectify'
def build_warp():
    if assets.does_asset_exist(folder + '/' + name):
        mat = assets.load_asset(folder + '/' + name)
        edit.delete_all_material_expressions(mat)
    else:
        mat = u.AssetToolsHelpers.get_asset_tools().create_asset(
            name, folder, u.Material, u.MaterialFactoryNew())
    mat.set_editor_property('shading_model', u.MaterialShadingModel.MSM_UNLIT)

    def node(kind, x, y, **props):
        n = edit.create_material_expression(mat, getattr(u, 'MaterialExpression' + kind), x, y)
        for key, value in props.items():
            n.set_editor_property(key, value)
        return n

    def link(a, b, pin, out=''):
        assert edit.connect_material_expressions(a, out, b, pin), (a, b, pin)

    # At each output pixel, sample the source at H_inverse * [u, v, 1] / w.
    uv = node('TextureCoordinate', -1400, -160)
    one = node('Constant', -1400, 40, r=1.0)
    pos = node('AppendVector', -1130, -120)
    link(uv, pos, 'A')
    link(one, pos, 'B')
    rows = []
    for i, values in enumerate([(1, 0, 0), (0, 1, 0), (0, 0, 1)]):
        param = node('VectorParameter', -1130, 100 + 230*i,
                     parameter_name='Row' + str(i), default_value=u.LinearColor(*values, 1))
        dot = node('DotProduct', -840, 220*i)
        link(pos, dot, 'A')
        link(param, dot, 'B')
        rows.append(dot)
    xy = node('AppendVector', -660, 0)
    link(rows[0], xy, 'A')
    link(rows[1], xy, 'B')
    div = node('Divide', -470, 0)
    link(xy, div, 'A')
    link(rows[2], div, 'B')
    sample = node('TextureSampleParameter2D', -280, 0, parameter_name='Snapshot',
                  texture=assets.load_asset('/Game/Lab/T_LabSatin'))
    link(div, sample, 'UVs')
    # Canvas material output goes directly into the display buffer. Match the
    # source texture's sRGB encoding after filtering in linear light.
    # Implement both sRGB branches with ordinary material nodes so the asset
    # is independent of editor-only function libraries.
    power = node('Power', 10, -150, const_exponent=1.0/2.4)
    link(sample, power, 'Base', 'RGB')
    scale = node('Multiply', 190, -150, const_b=1.055)
    link(power, scale, 'A')
    high = node('Subtract', 370, -150, const_b=.055)
    link(scale, high, 'A')
    toe = node('Min', 10, 140, const_b=.0031308)
    link(sample, toe, 'A', 'RGB')
    low = node('Multiply', 190, 140, const_b=12.92)
    link(toe, low, 'A')
    encode = node('Max', 550, 0)
    link(high, encode, 'A')
    link(low, encode, 'B')
    assert edit.connect_material_property(encode, '', u.MaterialProperty.MP_EMISSIVE_COLOR)
    edit.recompile_material(mat)
    assert assets.save_loaded_asset(mat, False)

build_warp()
path = '/Game/Maps/L_CircuitPreview'
if not assets.does_asset_exist(path):
    levels = u.get_editor_subsystem(u.LevelEditorSubsystem)
    actors = u.get_editor_subsystem(u.EditorActorSubsystem)
    assert levels.new_level(path)
    actors.spawn_actor_from_class(u.PlayerStart, u.Vector(0, 0, 100))
    floor = actors.spawn_actor_from_class(u.StaticMeshActor, u.Vector(0, 0, -10))
    floor.static_mesh_component.set_static_mesh(assets.load_asset('/Engine/BasicShapes/Cube'))
    floor.set_actor_scale3d(u.Vector(10, 10, .2))
    actors.set_selected_level_actors([])
    assert levels.save_current_level()
u.log('CIRCUIT_PREVIEW_READY')
