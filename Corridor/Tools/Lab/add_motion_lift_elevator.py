"""Add the independent vertical elevator reference to the saved motion-lift bay."""
import unreal as u

path='/Game/Maps/L_MotionLift'
levels=u.get_editor_subsystem(u.LevelEditorSubsystem)
actors=u.get_editor_subsystem(u.EditorActorSubsystem)
assets=u.EditorAssetLibrary
assert levels.load_level(path)
for a in actors.get_all_level_actors():
    if isinstance(a,u.PlayerStart):
        a.set_actor_rotation(u.Rotator(pitch=9,yaw=90,roll=0),False)

def spawn(name,xyz,rot=u.Rotator()):
    a=actors.spawn_actor_from_class(u.StaticMeshActor,u.Vector(*xyz),rot)
    a.set_actor_label('Lift_'+name)
    return a

cube=assets.load_asset('/Engine/BasicShapes/Cube')
mats={}
def part(name,pos,dim,mat='Trim',solid=False,tag='',rot=u.Rotator()):
    a=spawn(name,pos,rot)
    c=a.static_mesh_component
    c.set_static_mesh(cube)
    if mat not in mats:
        key=mat if mat in ['AgedAmber','Verdigris','Oxide','Phase/M_Phase','Phase/M_DualSteel'] else 'Lab'+mat
        mats[mat]=assets.load_asset('/Game/Lab/'+('' if '/' in key else 'M_')+key)
        assert mats[mat],key
    c.set_material(0,mats[mat])
    c.set_collision_profile_name(('BlockAllDynamic' if tag else 'BlockAll') if solid else 'NoCollision')
    c.set_mobility(u.ComponentMobility.MOVABLE if tag else u.ComponentMobility.STATIC)
    if tag: a.set_editor_property('tags',[tag])
    a.set_actor_scale3d(u.Vector(*(d/100. for d in dim)))
    return a

if not any(a.actor_has_tag('LiftElevator') for a in actors.get_all_level_actors()):
    x,y=450,-150
    part('ElevatorBack',(x,y+188,305),(280,20,610),'Recess',True)
    for yy in [y-173,y+173]:
        part('ElevatorRail',(x,yy,305),(10,10,610),'Trim',True)
        part('ElevatorRuler',(x-12,yy,305),(3,4,608),'Guide')
        for j in range(7):
            part('ElevatorScale',(x-14,yy,j*100+4),(3,22,4),'Guide')
    part('ElevatorCar',(x,y,-17),(240,266,34),'Frame',True,'LiftElevator')
    part('ElevatorPlate',(x,y,.5),(227,252,1),'Phase/M_DualSteel',False,'ElevatorDetail')
    for i in [-1,1]:
        part('ElevatorGlow',(x,y+i*126,1),(236,9,2),'AgedAmber',False,'ElevatorDetail')
        part('ElevatorTrim',(x+i*117,y,1),(6,248,2),'Verdigris',False,'ElevatorDetail')
        part('ElevatorSkirt',(x+i*122,y,-16),(5,258,11),'AgedAmber',False,'ElevatorDetail')
        part('ElevatorRailTop',(x,y+i*129,54),(210,6,10),'Trim',True,'ElevatorDetail')
        part('ElevatorStripe',(x,y+i*129,61),(212,5,4),'AgedAmber',False,'ElevatorDetail')
        for j in [-1,1]:
            part('ElevatorStanchion',(x+j*100,y+i*129,26),(10,9,59),'Frame',True,'ElevatorDetail')
            part('ElevatorBlock',(x+j*95,y+i*110,-43),(39,39,22),'SatinSteel',False,'ElevatorDetail')
    u.log('MOTION_LIFT_ELEVATOR_ADDED')
else:
    u.log('MOTION_LIFT_ELEVATOR_ALREADY_PRESENT')

# Keep the reference machine away from the central passage. Move the complete
# labelled assembly together so the saved map and the runtime attachments stay
# aligned. Its visual trajectory is shortened in MotionLiftHUD.cpp.
target=u.Vector(300,-650,-17)
elevator=next((a for a in actors.get_all_level_actors() if a.actor_has_tag('LiftElevator')),None)
if elevator:
    delta=target-elevator.get_actor_location()
    for a in actors.get_all_level_actors():
        if a.get_actor_label().startswith('Lift_Elevator'):
            a.set_actor_location(a.get_actor_location()+delta,False,False)
    u.log('MOTION_LIFT_ELEVATOR_RELOCATED')

# Put the carrier on the near side of the room. The second edit then has a
# visible six-metre front/back run to the receiver on the far side.
deck=next((a for a in actors.get_all_level_actors() if a.actor_has_tag('LiftShuttle')),None)
if deck:
    target_deck=u.Vector(900,-450,-17)
    delta=target_deck-deck.get_actor_location()
    if abs(delta.x)+abs(delta.y)+abs(delta.z)>1:
        for a in actors.get_all_level_actors():
            if a.actor_has_tag('LiftShuttle') or a.actor_has_tag('DeckDetail'):
                a.set_actor_location(a.get_actor_location()+delta,False,False)
        u.log('MOTION_LIFT_DECK_RELOCATED')

# The updated one-plane route no longer uses the overlook access. Remove the
# stair flight, its gallery pieces, and the elevator's opaque back board.
REMOVE_PREFIXES=('Lift_Stair','Lift_Tread','Lift_Stringer','Lift_StairRod',
                 'Lift_Rail','Lift_Strip','Lift_Gallery','Lift_Grating',
                 'Lift_Edge','Lift_Leg','Lift_Stanchion','Lift_Banister',
                 'Lift_EndCurb','Lift_EndLight','Lift_Survey','Lift_Path')
for a in list(actors.get_all_level_actors()):
    label=a.get_actor_label()
    if label=='Lift_ElevatorBack' or label.startswith(REMOVE_PREFIXES):
        actors.destroy_actor(a)
u.log('MOTION_LIFT_STAIRS_AND_DIVIDER_REMOVED')
assert levels.save_current_level()
assert levels.load_level(path)
