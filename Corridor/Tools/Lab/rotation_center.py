"""Build B7, the old-style arbitrary rotation-center room."""
import unreal as u

path = '/Game/Maps/L_RotationCenter'
levels = u.get_editor_subsystem(u.LevelEditorSubsystem)
actors = u.get_editor_subsystem(u.EditorActorSubsystem)
assets = u.EditorAssetLibrary
assert not assets.does_asset_exist(path), 'Existing rotation-center map left untouched'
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

def spawn(name, pos, rot=u.Rotator()):
    actor = actors.spawn_actor_from_class(u.StaticMeshActor, u.Vector(*pos), rot)
    actor.set_actor_label('Rotation_' + name)
    return actor

def part(name, pos, dims, finish='SatinSteel', solid=False, tag='', mesh=cube, rot=u.Rotator()):
    actor = spawn(name, pos, rot)
    component = actor.static_mesh_component
    component.set_static_mesh(mesh)
    component.set_material(0, material(finish))
    component.set_collision_profile_name(('BlockAllDynamic' if tag else 'BlockAll') if solid else 'NoCollision')
    component.set_cast_shadow(solid)
    component.set_mobility(u.ComponentMobility.MOVABLE if tag else u.ComponentMobility.STATIC)
    if tag:
        actor.set_editor_property('tags', [tag])
    actor.set_actor_scale3d(u.Vector(*(v / 100. for v in dims)))
    return actor

def light(name, pos, power, radius, color=(.55, .78, 1.), pitch=-72, yaw=0):
    actor = actors.spawn_actor_from_class(u.RectLight, u.Vector(*pos), u.Rotator(pitch=pitch, yaw=yaw))
    actor.set_actor_label('Rotation_' + name)
    component = actor.get_component_by_class(u.RectLightComponent)
    component.set_mobility(u.ComponentMobility.MOVABLE)
    component.set_editor_property('intensity_units', u.LightUnits.CANDELAS)
    component.set_editor_property('source_width', 180.)
    component.set_editor_property('source_height', 80.)
    component.set_editor_property('attenuation_radius', radius)
    component.set_editor_property('cast_shadows', False)
    component.set_light_color(u.LinearColor(*color, 1.))
    component.set_intensity(power)

# Compact industrial test room.
part('Floor', (0, 0, -20), (1900, 1900, 40), 'WornFloor', True)
part('BackWall', (0, 900, 320), (1900, 30, 680), 'Worn1', True)
part('LeftWall', (-950, 0, 320), (30, 1800, 680), 'Worn2', True)
part('RightWall', (950, 0, 320), (30, 1800, 680), 'Worn3', True)
part('Ceiling', (0, 0, 680), (1900, 1900, 30), 'WornTop', True)
for x in (-700, -350, 0, 350, 700):
    part('BackRib', (x, 882, 320), (16, 8, 620), 'Frame', True)
for y in (-650, -300, 50, 400, 750):
    part('FloorGuide', (0, y, 2), (1650, 4, 2), 'Guide')
light('FrontLight', (0, -500, 570), 64., 1000., (.45, .78, 1.))
light('BackLight', (0, 650, 560), 45., 850., (.35, .56, 1.), -70, 180)

# A dark false pit keeps the floor safe while making the mechanical arm read clearly.
part('Pit', (0, 220, 3), (760, 780, 5), 'Off')
for x in (-390, 390):
    part('PitEdge', (x, 220, 14), (10, 790, 12), 'Guide', True)
for y in (-160, 600):
    part('PitEdge', (0, y, 14), (790, 10, 12), 'Guide', True)

# Large fan reference on the left wall.
part('FanHousing', (-690, 470, 360), (280, 50, 280), 'Frame', True)
part('FanHub', (-690, 430, 360), (88, 88, 88), 'AgedAmber', True, 'RotationFan', cylinder,
     u.Rotator(pitch=90, yaw=0, roll=0))
for index, pos in enumerate(((-690, 392, 520), (-570, 430, 360), (-690, 468, 200), (-810, 430, 360))):
    part('FanBlade' + str(index), pos, (32, 180, 14), 'Verdigris', False,
         '', cube, u.Rotator(pitch=0, yaw=index * 90, roll=0))

# The arm starts with its center as the rotation center.
part('Arm', (0, 180, 250), (820, 42, 46), 'AgedAmber', True, 'RotationArm')
part('ArmRail', (0, 180, 282), (820, 8, 8), 'Guide', False)
part('ArmTip', (-410, 180, 250), (54, 54, 54), 'Verdigris', False, 'RotationArmTip', sphere)
part('CenterMarker', (0, 180, 250), (54, 54, 54), 'Guide', False, 'RotationCenter', sphere)
part('Battery', (410, 180, 302), (52, 52, 66), 'Oxide', True, 'RotationBattery')
part('BatteryCap', (410, 180, 338), (30, 30, 12), 'AgedAmber', False)
part('TargetReceiver', (350, 390, 300), (96, 96, 82), 'Verdigris', True, 'RotationReceiver')
part('ReceiverFace', (350, 338, 300), (58, 8, 48), 'Guide')
part('Gate', (650, 760, 150), (220, 26, 300), 'Frame', True, 'RotationGate')

# The pillar creates the deliberate mirror-direction trap.
part('Pillar', (180, 260, 240), (116, 116, 480), 'Oxide', True, 'RotationPillar', cylinder)
part('PillarRing', (180, 260, 470), (150, 150, 18), 'AgedAmber', False)
part('PillarRingLow', (180, 260, 20), (150, 150, 18), 'AgedAmber', False)
part('WarningStripe', (180, 202, 280), (72, 4, 260), 'Guide', False)

# A clear starting position with the arm in view.
player = actors.spawn_actor_from_class(u.PlayerStart, u.Vector(0, -760, 145), u.Rotator(pitch=-4, yaw=90, roll=0))
player.set_actor_label('Rotation_Entry')
actors.set_selected_level_actors([])
assert levels.save_current_level()
assert levels.load_level(path)

required = ('RotationArm', 'RotationArmTip', 'RotationCenter', 'RotationFan',
            'RotationBattery', 'RotationReceiver', 'RotationGate', 'RotationPillar')
for tag in required:
    assert any(a.actor_has_tag(tag) for a in actors.get_all_level_actors()), tag
u.log('ROTATION_CENTER_MAP_READY')
