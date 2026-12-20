"""Conceal the old exit before the player converts the vent. Safe on repeat runs."""
import unreal as u
levels=u.get_editor_subsystem(u.LevelEditorSubsystem)
actors=u.get_editor_subsystem(u.EditorActorSubsystem)
path='/Game/Maps/L_LabCorridor'
assert levels.load_level(path)
lab={a.get_actor_label():a for a in actors.get_all_level_actors()}
plug=lab['Lab_RotationPlug']
assert plug.actor_has_tag('RotationExit')
def mat(name):
    return u.EditorAssetLibrary.load_asset('/Game/Lab/M_Lab'+name)
# Remove only the no-collision target and its index marks, never the collision shell.
for key,a in lab.items():
    if key.startswith('Lab_Rotation') and any(k in key for k in ['Strip','Index','Track','Sill']):
        assert str(a.static_mesh_component.get_collision_profile_name())=='NoCollision'
        assert actors.destroy_actor(a)
if 'Lab_VentFacing' not in lab:
    panel=actors.spawn_actor_from_class(u.StaticMeshActor,u.Vector(3899.49,0,150),u.Rotator())
    panel.set_actor_label('Lab_VentFacing')
    panel.set_editor_property('tags',['VentFacing'])
    mesh=panel.static_mesh_component
    mesh.set_mobility(u.ComponentMobility.MOVABLE)
    mesh.set_static_mesh(u.EditorAssetLibrary.load_asset('/Engine/BasicShapes/Cube'))
    mesh.set_material(0,mat('Worn2'))
    mesh.set_collision_profile_name('NoCollision')
    mesh.set_cast_shadow(False)
    panel.set_actor_scale3d(u.Vector(.002,2.995,3))
parts=('LPier','RPier','Header','LSkirt','RSkirt')
for key in parts:
    part=lab['Lab_Rotation'+key]
    part.modify()
    part.set_editor_property('tags',['Vent'+key])
    component=part.static_mesh_component
    component.modify()
    component.set_mobility(u.ComponentMobility.MOVABLE)
    if not key.endswith('Skirt'):
        component.set_collision_profile_name('BlockAllDynamic')
actors.set_selected_level_actors([])
assert levels.save_current_level()
assert levels.load_level(path)
check=actors.get_all_level_actors()
assert len([a for a in check if a.actor_has_tag('VentFacing')])==1
assert len([a for a in check if a.actor_has_tag('RotationExit')])==1
for key in parts:
    part,=[a for a in check if a.actor_has_tag('Vent'+key)]
    assert part.static_mesh_component.get_editor_property('mobility')==u.ComponentMobility.MOVABLE
u.log('VENT_WALL_READY')
