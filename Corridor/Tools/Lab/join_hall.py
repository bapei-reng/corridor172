"""Join the existing guard corridor to the hall without changing the source level."""
import os
import unreal as u

levels=u.get_editor_subsystem(u.LevelEditorSubsystem)
actors=u.get_editor_subsystem(u.EditorActorSubsystem)
assets=u.EditorAssetLibrary
root=os.path.join(u.Paths.project_dir(),'Tools')
assert levels.load_level('/Game/Maps/L_Guard')
parts=[]
lights=[]
for a in actors.get_all_level_actors():
    p=a.get_actor_location()
    if p.x<0: continue  # Remove the back wall and its trim at the junction.
    pos=u.Vector(p.x+2400,p.y,p.z)
    if isinstance(a,u.RectLight):
        lights.append(pos)
    if not isinstance(a,u.StaticMeshActor): continue
    c=a.static_mesh_component
    parts.append((a.get_actor_label(),pos,a.get_actor_rotation(),a.get_actor_scale3d(),
        c.static_mesh.get_path_name(),c.get_material(0).get_path_name(),c.get_collision_profile_name(),
        list(a.tags),c.get_editor_property('cast_shadow')))
assert levels.load_level('/Game/Maps/L_Hall')
if not any(a.actor_has_tag('BreakDoor') for a in actors.get_all_level_actors()):
    for a in actors.get_all_level_actors():
        if a.get_actor_location().x>2450 and a.get_actor_label().startswith(('Return','Landing','Canopy','Cap')):
            assert actors.destroy_actor(a)
    for name,pos,rot,scale,mesh,mat,profile,tags,shadow in parts:
        a=actors.spawn_actor_from_class(u.StaticMeshActor,pos,rot)
        a.set_actor_label(name)
        a.set_editor_property('tags',tags)
        c=a.static_mesh_component
        if 'BreakDoor' in map(str,tags): c.set_mobility(u.ComponentMobility.MOVABLE)
        c.set_static_mesh(assets.load_asset(mesh))
        c.set_material(0,assets.load_asset(mat))
        c.set_collision_profile_name(profile)
        c.set_cast_shadow(shadow)
        a.set_actor_scale3d(scale)
    for p in lights:
        a=actors.spawn_actor_from_class(u.RectLight,p,u.Rotator(pitch=-90))
        c=a.get_component_by_class(u.RectLightComponent)
        c.set_mobility(u.ComponentMobility.MOVABLE)
        for key,value in dict(intensity_units=u.LightUnits.CANDELAS,source_width=140.,source_height=60.,
                              attenuation_radius=600.,cast_shadows=False).items():
            c.set_editor_property(key,value)
        c.set_light_color(u.LinearColor(.72,.86,1.,1.))
        c.set_intensity(22.)
ns={}
with open(os.path.join(root,'Art','hall_finish.py'),encoding='utf-8-sig') as f:
    exec(f.read(),ns)
ns['apply_finish'](actors,assets)
for tag,count in [('HallBlock',6),('HallExit',1),('BreakDoor',24)]:
    assert sum(a.actor_has_tag(tag) for a in actors.get_all_level_actors())==count,tag
actors.set_selected_level_actors([])
assert levels.save_current_level()
u.log('JOIN_OK')

