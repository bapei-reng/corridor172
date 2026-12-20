import unreal as u
for name in ('M_LabClearGlass','M_LabFrame'):
    m=u.EditorAssetLibrary.load_asset('/Game/Lab/'+name)
    u.MaterialEditingLibrary.recompile_material(m)
    u.EditorAssetLibrary.save_loaded_asset(m,False)
u.SystemLibrary.execute_console_command(u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world(),'AssetCompilingManager.FinishAllCompilation')
