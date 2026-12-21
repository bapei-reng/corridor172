"""Surface pass for the merged Hall. Caller owns loading and saving the level."""
import unreal as u


def apply_finish(actors, assets):
    tag = 'HallFinishHV07'
    def load(path):
        obj = assets.load_asset(path)
        if not obj:
            raise RuntimeError('Missing finish asset ' + path)
        return obj

    cube = load('/Engine/BasicShapes/Cube')
    cabinet = load('/Game/Lab/HV07/SM_HV07/StaticMeshes/SM_HV07')
    mats = {key: load('/Game/Lab/M_' + name) for key, name in dict(
        steel='LabSatinSteel', shadow='LabRecess', ivory='LabWorn2',
        grey='LabWornTop', deck='LabWornFloor', trim='LabTrim',
        oxide='Oxide', amber='AgedAmber', aqua='Verdigris').items()}

    def spawn(cls, label, pos, rot):
        a = actors.spawn_actor_from_class(cls, u.Vector(*pos), rot)
        a.set_actor_label('HF_' + label)
        a.set_editor_property('tags', [tag])
        return a

    def detail(label, pos, dims, finish=None, yaw=0):
        a = spawn(u.StaticMeshActor, label, pos, u.Rotator(yaw=yaw))
        c = a.static_mesh_component
        c.set_static_mesh(cube if finish else cabinet)
        if finish:
            c.set_material(0, mats[finish])
        c.set_collision_profile_name('NoCollision')
        c.set_cast_shadow(False)
        a.set_actor_scale3d(u.Vector(*(v/100 for v in dims)))

    def wash(label, pos, color, power, radius):
        a = spawn(u.RectLight, label, pos, u.Rotator(pitch=-90))
        c = a.get_component_by_class(u.RectLightComponent)
        c.set_mobility(u.ComponentMobility.MOVABLE)
        for prop, value in dict(intensity_units=u.LightUnits.CANDELAS,
                                source_width=100., source_height=42.,
                                attenuation_radius=float(radius), cast_shadows=False).items():
            c.set_editor_property(prop, value)
        c.set_light_color(u.LinearColor(*color, 1.))
        c.set_intensity(float(power))

    # Moving bodies receive only a material override. No fixed markings on them.
    for a in actors.get_all_level_actors():
        if a.actor_has_tag(tag):
            if not actors.destroy_actor(a):
                raise RuntimeError('Could not clear previous hall finish')
            continue
        if not isinstance(a, u.StaticMeshActor):
            continue
        name = a.get_actor_label()
        p = a.get_actor_location()
        key = None
        if a.actor_has_tag('HallBlock'):
            key = 'ivory'
        elif a.actor_has_tag('BreakDoor'):
            row = int(p.z//60)
            col = round((p.y+70)/28)
            key = ('oxide' if row == 1 else
                   'trim' if col in (0, 5) else
                   'grey' if (col+row)%2 else 'steel')
        elif a.actor_has_tag('HallExit'):
            key = 'grey'
        elif name.startswith('Lookout'):
            key = 'steel'
        elif name.startswith(('Deck', 'Floor')) and p.z < 0:
            key = 'deck'
        elif name.startswith('Jamb') and abs(p.x-2800)<2:
            key = 'shadow'
        elif name.startswith('Socket'):
            key = 'aqua'
        if key:
            a.static_mesh_component.modify()
            a.static_mesh_component.set_material(0, mats[key])

    # Aqua brackets mark original block stations even after a block is moved.
    for x,y in [(1170,-680),(970,-680),(770,-680),(880,600),(1450,420),(1800,-370)]:
        for s in (-1,1):
            for t in (-1,1):
                detail('Dock', (x+s*54,y+t*45,.53), (2,17,.36), 'aqua')

    # Lookout front faces +Y. Leave the top and the entire sightline clear.
    for x in (440,510,580):
        detail('Bay', (x,-554,135), (64,2,232), 'shadow')
        detail('Skin', (x,-552.5,135), (57,1.2,221), 'grey')
        for z in (41,48,55):
            detail('Louvre', (x,-551,z), (41,2,3), 'trim')
    for z in (14,258):
        detail('Band', (510,-553,z), (220,4,8), 'oxide')
    for x in (417,603):
        detail('Beacon', (x,-551,215), (4,2,49), 'aqua')
    detail('Rim', (621,-680,258), (2,247,9), 'oxide')
    detail('RimGuide', (622.5,-680,259), (1,194,2), 'aqua')

    # Outer jamb faces only. Aperture half widths are 100 and 84 cm.
    for x,w,h,accent in [(2400,100,270,'aqua'),(2785,84,240,'amber')]:
        for s in (-1,1):
            y = s*(w+27)
            detail('Frame', (x-1,y,h/2), (2,34,h), 'steel')
            detail('Seal', (x-2.5,y,h/2), (1,24,h-8), 'shadow')
            detail('Rail', (x-3.5,y+s*9,h/2), (1,4,h-12), 'oxide')
            for z in (24, h-24):
                detail('Shoe', (x-4,y,z), (3,31,26), 'trim')
            for j in range(4):
                detail('Index', (x-3.5,y-s*4,107+10*j), (1,11,5), accent)
        detail('Header', (x-2,0,h+12), (4,2*w,22), 'shadow')
        detail('HeaderLamp', (x-4.5,0,h+11), (1,104,4), accent)

    # HV07 native dimensions ~120 x 51 x 183 cm. Seat backs into outer walls.
    detail('Breaker', (3200,140,154), (40,40,40))
    detail('Relay', (3590,-445,154), (40,40,40), yaw=-90)
    for y in (-205,-495,-715):
        for s in (-1,1):
            x = 3450+s*145
            detail('Conduit', (x,y,156), (3,12,240), 'trim')
            for z in (46,261):
                detail('Collar', (x,y,z), (5,18,8), 'oxide')
            detail('Marker', (x-s*2,y,71), (1.5,6,28), 'aqua')
    for x in (3060,3240,3420):
        detail('Turn', (x,146,63), (76,2,4), 'aqua')
    wash('Lookout', (496,-661,526), (.63,.88,1.), 66, 600)
    wash('Portal', (2220,0,392), (.61,.84,1.), 48, 495)
    wash('Breach', (2675,0,278), (1.,.55,.24), 26, 338)
    wash('Turn', (3440,-118,279), (.52,.86,1.), 20, 365)
