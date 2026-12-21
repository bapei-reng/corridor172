import unreal as u
import os
folder='/Game/Lab/HV07'
assets=u.EditorAssetLibrary
tools=u.AssetToolsHelpers.get_asset_tools()
for file in ['SM_HV07.glb','T_HV07.png']:
    task=u.AssetImportTask()
    task.filename=os.path.abspath(os.path.join(u.Paths.project_dir(),'Tools/Art',file))
    task.destination_path=folder
    task.automated=True
    task.save=True
    tools.import_asset_tasks([task])
    for obj in task.get_objects():
        u.log('HV_RESULT '+obj.get_path_name())
        if isinstance(obj,u.StaticMesh):
            u.log('HV_SIZE '+str(obj.get_bounds().box_extent))
