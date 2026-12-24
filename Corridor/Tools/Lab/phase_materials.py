import unreal as u
assets=u.EditorAssetLibrary
actors=u.get_editor_subsystem(u.EditorActorSubsystem)
assert u.get_editor_subsystem(u.LevelEditorSubsystem).load_level('/Game/Maps/L_NegativeSpace')
meshes=[]
for name in ['Phase/SM_Iris','Phase/SM_Winch','Phase/SM_Relay','Gear/SM_Shield','Gear/SM_Drone','Gear/SM_Hammer']:
    path='/Game/Lab/'+name+'/StaticMeshes/'+name.split('/')[-1]
    mesh=assets.load_asset(path)
    a=actors.spawn_actor_from_class(u.StaticMeshActor,u.Vector(0,0,0))
    a.static_mesh_component.set_static_mesh(mesh)
    meshes.append(mesh)
for mesh in meshes:
    m=mesh.get_material(0)
    u.log('PHASE_READY '+m.get_path_name())
    assert assets.save_loaded_asset(m,True)

