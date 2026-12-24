"""UE 5.8 editor script. Build the independent P4 room once."""
import unreal as u,os,math
path=os.path.join(u.Paths.project_dir(),'Tools/Lab/phases.py')
with open(path,encoding='utf-8-sig') as f:
    setup=f.read().split('def chamber(')[0]
exec(setup.replace('T_PhasePanel','T_DualSteel').replace('M_Phase','M_DualSteel'))
lock=imported('SM_DualLock','glb')
def dual():
    spawn(u.PlayerStart,'Entry',(141,0,100))
    box('VaultRoof',(1500,0,1810),(3000,3000,20),'Ceiling')
    for x,y,w,d in [(365,0,730,3000),(2635,0,730,3000),(1500,-1135,1540,730),(1500,1135,1540,730)]:
        box('Deck',(x,y,-20),(w,d,40),'WornFloor')
    box('Pit',(1500,0,-690),(1540,1540,30),'Recess')
    for i in range(4):
        def local(name,x,y,z,w,d,h,m='Trim',solid=False):
            for j in range(i): x,y,w,d=-y,x,d,w
            return box(name,(x+1500,y,z),(w,d,h),m,solid)
        local('Wall',1510,0,560,20,3000,2480,'SatinSteel',True)
        local('PitWall',788,0,-350,36,1580,690,'Trim',True)
        local('Lip',778,0,5,16,1540,10,'Guide')
        # Invisible guard at the lip keeps the negative elevation unobstructed.
        lip=local('Guard',770,0,115,8,1540,240,'Trim',True)
        lip.set_actor_hidden_in_game(True)
        lip.static_mesh_component.set_cast_shadow(False)
        local('PitRing',754,0,-202,14,1520,8,'Guide')
        for n in range(-3,4):
            y=n*420
            for z in [304,935,1551]:
                a=local('Cassette',1495,y,z,7,406,598)
                a.static_mesh_component.set_material(0,finish)
            local('Buttress',1460,y+207,900,72,32,1800,'Recess')
            local('AmberStrip',1417,y+207,780,8,10,1030,'Guide')
            local('WallLamp',1460,y,510,16,226,10,'Diffuser')
        for h in [60,642,1320,1760]:
            local('Rib',1471,0,h,50,3000,36,'Trim')
        for y in [-540,540]:
            local('Column',710,y,-380,90,100,510,'SatinSteel')
            local('Drain',655,y,-380,8,8,490,'Guide')
        local('Truss',810,0,1680,80,3000,200,'Recess')
        local('Halo',810,0,1575,15,1710,7,'Diffuser')
    for x in [355,1500,2645]:
        for y in [-1120,0,1120]:
            lamp(x,y,1120,1970.)
            for a in [-70,70]: box('Hanger',(x+a,y,1460),(5,5,680),'Trim',False)
    for x,y,n in [(464,0,1),(1500,-1036,2),(560,-940,3)]:
        for side in [-1,1]:
            for t in [-1,1]:
                box('Locator',(x+side*51,y+t*66,1),(34,5,1),'Guide',False)
                box('Locator',(x+side*66,y+t*51,1),(5,34,1),'Guide',False)
        for j in range(n):
            box('Index',(x+(j-(n-1)/2)*14,y,1),(6,47,1),'Diffuser',False)
    for x,y,w,d in [(464,-494,3,812),(986,-1050,860,3),(2030,-1050,900,3),(2480,-525,3,1050),(2570,0,180,3)]:
        box('Path',(x,y,.6),(w,d,1),'Guide',False)
    for i in range(5):
        for j in range(4):
            a=box('Shell',(281,(i-2)*66,42+j*84),(18,65,83),'Trim',True,'DualCover')
            if (i+j)%2==0:a.static_mesh_component.set_material(0,finish)
    for side in [-1,1]:
        box('GateWall',(2710,side*827,310),(40,1346,620),'Trim',True)
        box('GateLine',(2681,side*159,190),(9,7,380),'Guide',False)
        box('EmitterRail',(1808,-1050+side*47,150),(54,14,110),'Trim',True)
        feature(assets.load_asset('/Game/Lab/Phase/SM_Winch/StaticMeshes/SM_Winch'),2520,side*408,0,228,90)
        feature(assets.load_asset('/Game/Lab/Phase/SM_Relay/StaticMeshes/SM_Relay'),281,side*222,0,214,90)
    box('Emitter',(1810,-1050,150),(60,84,78),'Recess',True)
    box('Lens',(1777,-1050,150),(9,48,21),'Diffuser',False)
    box('Lintel',(2710,0,500),(44,320,240),'Trim')
    box('Portal',(2970,0,186),(20,320,370),'Diffuser',False)
    gate=box('Lift',(2710,0,190),(32,308,380),'Trim',True,'DualGate')
    gate.static_mesh_component.set_material(0,finish)
    a=spawn(u.StaticMeshActor,'MechanicalLock',(2600,0,184),u.Rotator(yaw=90))
    c=a.static_mesh_component
    c.set_mobility(u.ComponentMobility.MOVABLE)
    a.set_editor_property('tags',['DualLock'])
    c.set_static_mesh(lock)
    c.set_collision_profile_name('NoCollision')
    b=lock.get_bounds()
    s=123/max(b.box_extent.x,b.box_extent.y,b.box_extent.z)
    a.set_actor_scale3d(u.Vector(s,s,s))
    a.set_actor_location(u.Vector(2676-b.box_extent.y*s+b.origin.y*s,-b.origin.x*s,186-b.origin.z*s),False,False)
    u.log('DUAL_LOCK '+str(b.box_extent))
generate('L_DualProjection',dual)
assert levels.load_level('/Game/Maps/L_DualProjection')
assert assets.save_loaded_asset(lock.get_material(0),True)
u.log('PHASE_READY L_DualProjection')

