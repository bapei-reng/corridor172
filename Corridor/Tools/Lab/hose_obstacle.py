"""Build the standalone B6 hose-obstacle room with the existing lab kit."""
import unreal as u

path = '/Game/Maps/L_HoseObstacle'
levels = u.get_editor_subsystem(u.LevelEditorSubsystem)
actors = u.get_editor_subsystem(u.EditorActorSubsystem)
assets = u.EditorAssetLibrary
if assets.does_asset_exist(path):
    assets.delete_asset(path)
assert levels.new_level(path)

cube = assets.load_asset('/Engine/BasicShapes/Cube')
cylinder = assets.load_asset('/Engine/BasicShapes/Cylinder')
sphere = assets.load_asset('/Engine/BasicShapes/Sphere')
mats = {}

def material(name):
    if name not in mats:
        key = {
            'Oxide': 'M_Oxide',
            'AgedAmber': 'M_AgedAmber',
            'Verdigris': 'M_Verdigris',
        }.get(name, name if name.startswith('M_') else 'M_Lab' + name)
        mats[name] = assets.load_asset('/Game/Lab/' + key)
        assert mats[name], key
    return mats[name]

def spawn(cls, name, pos, rot=u.Rotator()):
    actor = actors.spawn_actor_from_class(cls, u.Vector(*pos), rot)
    actor.set_actor_label('Hose_' + name)
    return actor

def part(name, pos, dims, finish='SatinSteel', solid=False, tag='', mesh=cube, rot=u.Rotator()):
    actor = spawn(u.StaticMeshActor, name, pos, rot)
    component = actor.static_mesh_component
    component.set_static_mesh(mesh)
    component.set_material(0, material(finish))
    if tag:
        actor.set_editor_property('tags', [tag])
        component.set_mobility(u.ComponentMobility.MOVABLE)
    component.set_collision_profile_name(('BlockAllDynamic' if tag else 'BlockAll') if solid else 'NoCollision')
    component.set_cast_shadow(solid)
    actor.set_actor_scale3d(u.Vector(*(v / 100. for v in dims)))
    return actor

def light(name, pos, power, radius, color=(.62, .82, 1.), pitch=-90, yaw=0):
    actor = spawn(u.RectLight, name, pos, u.Rotator(pitch=pitch, yaw=yaw))
    component = actor.get_component_by_class(u.RectLightComponent)
    component.set_mobility(u.ComponentMobility.MOVABLE)
    for key, value in dict(intensity_units=u.LightUnits.CANDELAS, source_width=180.,
                           source_height=80., attenuation_radius=radius,
                           cast_shadows=False).items():
        component.set_editor_property(key, value)
    component.set_light_color(u.LinearColor(*color, 1.))
    component.set_intensity(power)

# Compact inspection bay. The open front keeps the first-person view readable.
part('Floor', (0, 0, -20), (1800, 1500, 40), 'WornFloor', True)
part('BackWall', (0, 720, 300), (1800, 30, 640), 'Worn1', True)
part('LeftWall', (-900, 0, 300), (30, 1500, 640), 'Worn2', True)
part('RightWall', (900, 0, 300), (30, 1500, 640), 'Worn3', True)
part('Ceiling', (0, 0, 640), (1800, 1500, 30), 'WornTop', True)
for x in (-650, -325, 0, 325, 650):
    part('BackRib', (x, 698, 300), (16, 8, 580), 'Frame')
    part('CeilingTrim', (x, 620, 616), (12, 160, 8), 'Guide')
for y in (-540, -180, 180, 540):
    part('FloorGuide', (0, y, 2), (1500, 4, 2), 'Guide')
for y in (-430, 430):
    part('SideBeam', (0, y, 570), (1550, 20, 32), 'Recess')

light('FrontLight', (0, -470, 510), 58., 900., (.48, .78, 1.), -72, 0)
light('BackLight', (0, 520, 500), 42., 800., (.36, .62, 1.), -72, 180)
light('CableLight', (0, 0, 520), 18., 420., (1., .25, .06), -90, 0)

# The two fixed energy ports sit on the same front-facing rail.
part('Source', (-430, 0, 155), (86, 105, 72), 'Oxide', True, 'HoseSource')
part('Receiver', (430, 0, 155), (86, 105, 72), 'Verdigris', True, 'HoseReceiver')
part('SourceFace', (-476, -54, 155), (5, 66, 47), 'AgedAmber')
part('ReceiverFace', (476, -54, 155), (5, 66, 47), 'Guide')
part('SourceRail', (0, 0, 113), (940, 16, 12), 'Frame')
part('SourceRailLight', (0, -10, 121), (910, 4, 3), 'Guide')

# High-voltage cable. Its top is deliberately close to the visual hose arc.
part('Cable', (0, 0, 240), (34, 34, 450), 'AgedAmber', True, 'HoseCable', cylinder)
part('CableSleeve', (0, 0, 240), (55, 55, 430), 'Oxide', False, 'HoseCableSleeve', cylinder)
for z in (55, 155, 255, 355, 445):
    part('CableClamp', (0, 0, z), (72, 72, 12), 'Frame', True, '', cylinder)

# These are editable spatial handles. The runtime HUD moves them with the curve.
for i, x in enumerate((-220, 220)):
    part('Control%d' % i, (x, 0, 155), (32, 32, 32), 'Guide', False, 'HoseControl', sphere)

# A simple service gate opens after the route has cleared the cable.
part('Gate', (0, 652, 160), (300, 28, 320), 'SatinSteel', True, 'HoseGate')
part('GateLight', (0, 634, 315), (250, 5, 6), 'AgedAmber')
part('ExitFloor', (0, 850, -20), (520, 350, 40), 'WornFloor', True)

spawn(u.PlayerStart, 'Entry', (0, -560, 100), u.Rotator(pitch=-5, yaw=90, roll=0))
actors.set_selected_level_actors([])
assert levels.save_current_level()
assert levels.load_level(path)
level_actors = actors.get_all_level_actors()
for tag, count in [('HoseSource', 1), ('HoseReceiver', 1), ('HoseCable', 1), ('HoseGate', 1)]:
    assert sum(a.actor_has_tag(tag) for a in level_actors) == count, tag
assert sum(a.actor_has_tag('HoseControl') for a in level_actors) == 2
u.log('HOSE_OBSTACLE_MAP_READY')
