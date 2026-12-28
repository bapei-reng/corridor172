"""UE 5.8 Python commandlet. Reuse previously imported street assets."""
import os
import unreal as u

assets = u.EditorAssetLibrary
root = '/Game/Lab/Gear/Street'
source = os.path.join(u.Paths.project_dir(), 'Tools/Art')

for name in ['SM_StreetBall', 'SM_StreetBoomerang', 'SM_StreetTop', 'SM_StreetSpeaker',
             'T_StreetAtlas', 'T_StreetRibbon', 'T_StreetTri', 'T_StereoFlow']:
    mesh = name.startswith('SM_')
    path = root + '/' + name + ('/StaticMeshes/' + name if mesh else '')
    if not assets.does_asset_exist(path):
        task = u.AssetImportTask()
        task.filename = os.path.abspath(os.path.join(source, name + ('.glb' if mesh else '.png')))
        if not os.path.isfile(task.filename):
            u.log_warning('STREET_PENDING ' + name)
            continue
        task.destination_path = root
        task.automated = True
        task.save = True
        u.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    obj = assets.load_asset(path)
    assert obj, path
    if mesh:
        assert isinstance(obj, u.StaticMesh)
        if name != 'SM_StreetSpeaker' and not obj.get_editor_property('allow_cpu_access'):
            obj.set_editor_property('allow_cpu_access', True)
            assert assets.save_loaded_asset(obj, False)
        u.log('STREET_MESH ' + name + ' ' + str(obj.get_bounds().origin) + ' ' + str(obj.get_bounds().box_extent))
    else:
        assert isinstance(obj, u.Texture2D)
        if name == 'T_StereoFlow':
            obj.set_editor_property('compression_settings', u.TextureCompressionSettings.TC_VECTOR_DISPLACEMENTMAP)
            obj.set_editor_property('mip_gen_settings', u.TextureMipGenSettings.TMGS_NO_MIPMAPS)
            obj.set_editor_property('never_stream', True)
            obj.set_editor_property('srgb', False)
            assert assets.save_loaded_asset(obj, False)
        u.log('STREET_INK ' + name + ' ' + str(obj.blueprint_get_size_x()) + 'x' + str(obj.blueprint_get_size_y()))
