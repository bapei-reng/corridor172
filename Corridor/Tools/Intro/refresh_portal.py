"""Refresh serialized viewport geometry after changing the native portal profile."""
import unreal as u
levels=u.get_editor_subsystem(u.LevelEditorSubsystem)
actors=u.get_editor_subsystem(u.EditorActorSubsystem)
path='/Game/Maps/L_Intro'
def portal():
    assert levels.load_level(path)
    hits=[x for x in actors.get_all_level_actors() if isinstance(x,u.IntroPortal)]
    assert len(hits)==1
    return hits[0]
def verify(a):
    mesh=a.get_component_by_class(u.ProceduralMeshComponent)
    mat=mesh.get_material(0).get_name()
    half_width=mesh.get_local_bounds() if hasattr(mesh,'get_local_bounds') else a.get_actor_bounds(False)[1]
    u.log('ENTRY_VIEWPORT '+mat+' '+str(half_width))
    assert mat=='M_ArrivalGlow'
a=portal()
a.modify()
a.set_editor_property('tags',a.get_editor_property('tags'))
verify(a)
assert levels.save_current_level()
verify(portal())
u.log('ENTRY_REFRESH_OK')
