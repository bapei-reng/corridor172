import unreal as u
assert u.get_editor_subsystem(u.LevelEditorSubsystem).load_level('/Game/Maps/L_LabCorridor')
actors=u.get_editor_subsystem(u.EditorActorSubsystem).get_all_level_actors()
box=[a for a in actors if isinstance(a,u.StaticMeshActor)]
assert len([a for a in actors if isinstance(a,u.PlayerStart)])==1
lights=[a for a in actors if isinstance(a,u.RectLight)]
assert len(lights)==9
for l in lights:
    c=l.get_component_by_class(u.RectLightComponent)
    assert c.get_editor_property('cast_shadows')
    u.log('CHECK_LIGHT '+str(l.get_actor_forward_vector())+' '+str(c.get_editor_property('intensity')))
bounds={}
mats=set()
for a in box:
    c=a.static_mesh_component
    m=c.get_material(0)
    mats.add(m)
    assert m.get_path_name().startswith('/Game/Lab/'),m
    if str(c.get_collision_profile_name())=='BlockAll':
        assert c.get_collision_response_to_channel(u.CollisionChannel.ECC_PAWN)==u.CollisionResponseType.ECR_BLOCK
        bounds[a.get_actor_label()[4:]]=a.get_actor_bounds(True)
for axis,near,far,low,high in [('x','StartWall','EndWall',-100,4400),('y','Left','Right',-150,150),('z','Floor','Ceiling',0,300)]:
    p,e=bounds[near]
    q,f=bounds[far]
    assert getattr(p+e,axis)==low and getattr(q-f,axis)==high
assert len([a for a in box if a.actor_has_tag('VentFacing')])==1
assert not any(a.get_actor_label().startswith('Lab_Rotation') and any(k in a.get_actor_label() for k in ['Strip','Index','Track','Sill']) for a in box)
plug=next(a for a in box if a.actor_has_tag('RotationExit'))
assert plug.static_mesh_component.get_collision_response_to_channel(u.CollisionChannel.ECC_PAWN)==u.CollisionResponseType.ECR_BLOCK
center,extent=plug.get_actor_bounds(True)
assert abs(center.y)<.01 and abs(center.z-100)<.01
assert abs(extent.y-45)<.01 and abs(extent.z-100)<.01
left,l=bounds['RotationLPier']
right,r=bounds['RotationRPier']
top,t=bounds['RotationHeader']
assert abs((right-r).y-(left+l).y-90.)<.01 and abs((top-t).z-200.)<.01
doors=[a for a in actors if isinstance(a,u.LabGlassDoor)]
assert len(doors)==1
d=doors[0]
assert d.is_locked() and not d.is_fully_open()
pane=next(c for c in d.get_components_by_class(u.StaticMeshComponent) if c.get_name()=='Pane')
assert pane.get_material(0).get_name()=='M_LabClearGlass'
assert pane.get_collision_response_to_channel(u.CollisionChannel.ECC_PAWN)==u.CollisionResponseType.ECR_BLOCK
assert d.unlock_and_open() and not d.unlock_and_open()
assert not d.is_locked()
d.reset_and_lock()
assert d.is_locked() and not d.is_fully_open()

u.log('CHECK_PASS: lab divider, pane collision, lock, one-shot and reset')

