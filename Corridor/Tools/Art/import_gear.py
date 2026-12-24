"""Import the approved Rodin equipment once, with no paid requests."""
import unreal as u
import os
assets=u.EditorAssetLibrary
tools=u.AssetToolsHelpers.get_asset_tools()
for key in ['Shield','Hammer','Drone','RustWrench','BrokenBot']:
    name='SM_'+key
    folder='/Game/Lab/Gear'
    if assets.does_asset_exist(folder+'/'+name+'/StaticMeshes/'+name): continue
    task=u.AssetImportTask()
    task.filename=os.path.abspath(os.path.join(u.Paths.project_dir(),'Tools/Art',name+'.glb'))
    task.destination_path=folder
    task.automated=True
    task.save=True
    tools.import_asset_tasks([task])
    meshes=[o for o in task.get_objects() if isinstance(o,u.StaticMesh)]
    assert len(meshes)==1
    for m in meshes:
        u.log('GEAR '+m.get_path_name()+' '+str(m.get_bounds().origin)+' '+str(m.get_bounds().box_extent))
