"""Author the guard's grounded animations and collision-tested patrol; run only with the user's editor closed."""
import datetime
import heapq
import json
import math
import re
import shutil
from pathlib import Path
import unreal as u

ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/'Saved/GuardPatrol';OUT.mkdir(parents=True,exist_ok=True)
assert '-run=pythonscript' in u.SystemLibrary.get_command_line().lower()
backup=ROOT/'Saved/Backups'/('guard_patrol_'+datetime.datetime.now().strftime('%Y%m%d_%H%M%S'))
backup.mkdir(parents=True)
shutil.copy2(ROOT/'Content/Maps/PrisonLayout.umap',backup/'PrisonLayout.umap')
assert u.EditorLoadingAndSavingUtils.load_map('/Game/Maps/PrisonLayout')
E=u.get_editor_subsystem(u.EditorActorSubsystem);A=u.EditorAssetLibrary
world=u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
actors=list(E.get_all_level_actors());by_name={a.get_name():a for a in actors}
old=next(a for a in actors if a.actor_has_tag('NPC.Guard.Office'))
old_position=old.get_actor_location();old_rotation=old.get_actor_rotation();old_scale=old.get_actor_scale3d()
source='/Game/COP/idle/SkeletalMeshes/'
stem='Meshy_AI_Officer_Broadside_20261230_animated_mixamo_All_animation'
mesh=u.load_asset(source+stem);idle=u.load_asset(source+stem+'Idle')
def find_clip(folder,ending):
    paths=[str(p) for p in A.list_assets('/Game/COP/'+folder,recursive=True) if str(p).split('.')[-1].endswith(ending)]
    assert len(paths)==1,(folder,ending,paths)
    return u.load_asset(paths[0])
walk=find_clip('walk','Thoughtful_Walk')
tap=find_clip('tap','Personalized_Gesture')
destination='/Game/Prison/NPC/OfficeGuard/Patrol'
result=u.GlistLocomotionBuilder.build_office_guard(mesh,idle,walk,tap,destination)
assert result.startswith('SUCCESS'),result
speed=float(re.search(r'walk_speed=([\d.]+)',result)[1])
anim_class=u.load_class(None,destination+'/ABP_OfficeGuard.ABP_OfficeGuard_C');assert anim_class

leaves=[by_name[n] for n in ('StaticMeshActor_3393','StaticMeshActor_3394')]
allowed={old.get_name(),*[a.get_name() for a in leaves]}
def snapshot():
    rows={}
    for a in E.get_all_level_actors():
        if a.get_name() in allowed or a.actor_has_tag('GuardPatrol.Created'):continue
        rows[a.get_name()]=[list(a.get_actor_location().to_tuple()),list(a.get_actor_rotation().to_tuple()),list(a.get_actor_scale3d().to_tuple()),
            [[c.static_mesh.get_path_name() if c.static_mesh else None,[m.get_path_name() if m else None for m in c.get_materials()]] for c in a.get_components_by_class(u.StaticMeshComponent)]]
    return rows
before=snapshot()
gates=[a for a in actors if isinstance(a,u.GlistLiftGate)]
lift=gates[0] if gates else E.spawn_actor_from_class(u.GlistLiftGate,u.Vector(1050,-179,0))
lift.set_actor_label('Guard patrol | Central rising grilles');lift.set_folder_path('Gameplay/NPCs/Guard patrol')
lift.tags=['GuardPatrol.Created'];lift.set_editor_property('leaves',leaves)
lift.set_editor_property('travel',u.Vector(0,0,290));lift.set_editor_property('duration',2.5)
for leaf in leaves:
    leaf.tags=[t for t in leaf.tags if str(t) not in ('CellRelease.Moving','CellRelease.Collision','GuardPatrol.LiftLeaf')]+[u.Name('GuardPatrol.LiftLeaf')]
    leaf.static_mesh_component.set_mobility(u.ComponentMobility.MOVABLE)

if isinstance(old,u.GlistGuard):guard=old
else:
    guard=E.spawn_actor_from_class(u.GlistGuard,old_position+u.Vector(0,0,96.85),u.Rotator(yaw=old_rotation.yaw+90))
    guard.set_actor_scale3d(old_scale)
guard.set_actor_label('Guard | Office patrol');guard.set_folder_path('Gameplay/NPCs')
guard.tags=['NPC.Guard.Office','GuardPatrol.Created']
guard.mesh.set_skeletal_mesh_asset(mesh);guard.mesh.set_anim_instance_class(anim_class)
guard.mesh.set_update_animation_in_editor(True)
guard.set_editor_property('max_health',300)
guard.set_editor_property('walk_speed',speed);guard.set_editor_property('initial_delay',2.0)
guard.set_editor_property('tap_animation',u.load_asset(destination+'/A_GuardTap'))

# The fixed route is baked against the actual collision, with closed doors excluded
# only for planning. Runtime character movement keeps collision and waits for each door.
ignored=[old,guard,lift]+[a for a in actors if isinstance(a,u.GlistRoomDoor) or a.actor_has_tag('CellRelease.Moving')]+leaves
ignored=list(dict.fromkeys(ignored));free_cache={};edge_cache={};STEP=25.0
def clear_segment(a,b):
    hit=u.SystemLibrary.capsule_trace_single(world,u.Vector(a[0],a[1],97.15),u.Vector(b[0],b[1],97.15),
        35,95,u.TraceTypeQuery.TRACE_TYPE_QUERY1,False,ignored,u.DrawDebugTrace.NONE,True)
    return hit is None or not hit.to_tuple()[0]
def free(p):
    key=(round(p[0],3),round(p[1],3))
    if key not in free_cache:
        hit=u.SystemLibrary.line_trace_single(world,u.Vector(*key,35),u.Vector(*key,-35),u.TraceTypeQuery.TRACE_TYPE_QUERY1,False,ignored,u.DrawDebugTrace.NONE,True)
        free_cache[key]=bool(hit is not None and hit.to_tuple()[0] and abs(hit.to_tuple()[5].z)<5 and clear_segment(key,(key[0]+.01,key[1])))
    return free_cache[key]
def accessible(goal):
    if free(goal):return tuple(goal)
    for radius in (25,50,75):
        for dx,dy in ((radius,0),(-radius,0),(0,radius),(0,-radius),(radius,radius),(-radius,-radius),(radius,-radius),(-radius,radius)):
            p=(goal[0]+dx,goal[1]+dy)
            if free(p):return p
    raise AssertionError('No standing space near '+str(goal))
def path(start,end):
    start,end=tuple(start),accessible(end)
    if clear_segment(start,end):return [end]
    # Anchor the grid to the destination so narrow door approaches remain centred.
    def pos(k):return (end[0]+k[0]*STEP,end[1]+k[1]*STEP)
    root=(round((start[0]-end[0])/STEP),round((start[1]-end[1])/STEP))
    if not free(pos(root)) or not clear_segment(start,pos(root)):
        options=[(root[0]+x,root[1]+y) for x in range(-2,3) for y in range(-2,3)]
        options=[k for k in options if free(pos(k)) and clear_segment(start,pos(k))]
        assert options,('Cannot leave',start)
        root=min(options,key=lambda k:math.dist(start,pos(k)))
    margin=12;minx=min(root[0],0)-margin;maxx=max(root[0],0)+margin
    miny=min(root[1],0)-margin;maxy=max(root[1],0)+margin
    cost={root:0};parent={};queue=[(math.hypot(*root),0,root)]
    while queue:
        _,g,k=heapq.heappop(queue)
        if g>cost[k]+.001:continue
        if k==(0,0):break
        for dx,dy in ((1,0),(-1,0),(0,1),(0,-1),(1,1),(1,-1),(-1,1),(-1,-1)):
            n=(k[0]+dx,k[1]+dy)
            if not(minx<=n[0]<=maxx and miny<=n[1]<=maxy) or not free(pos(n)):continue
            edge=(pos(k),pos(n))
            if edge not in edge_cache:edge_cache[edge]=clear_segment(*edge)
            if not edge_cache[edge]:continue
            ng=g+math.hypot(dx,dy)
            if ng>=cost.get(n,float('inf')):continue
            cost[n]=ng;parent[n]=k;heapq.heappush(queue,(ng+math.hypot(*n),ng,n))
    assert (0,0) in cost,('No route',start,end,len(cost))
    nodes=[end];k=(0,0)
    while k!=root:k=parent[k];nodes.append(pos(k))
    nodes.reverse();points=[start]+nodes;simple=[];i=0
    while i<len(points)-1:
        j=len(points)-1
        while j>i+1 and not clear_segment(points[i],points[j]):j-=1
        simple.append(points[j]);i=j
    return simple

stops=[];route_report=[];current=(old_position.x,old_position.y)
def stop(label,goal,focus,action=u.GuardAction.INSPECT,target=None,before_wait=0,after_wait=2,via=()):
    global current
    points=[]
    for destination_point in [*via,goal]:
        segment=path(current,destination_point);points.extend(segment);current=segment[-1]
    row=u.GuardPatrolStop();row.set_editor_property('label',label)
    row.set_editor_property('path',[u.Vector(x,y,0) for x,y in points])
    row.set_editor_property('look_at',u.Vector(*focus));row.set_editor_property('action',action)
    row.set_editor_property('target',target);row.set_editor_property('wait_before',before_wait);row.set_editor_property('wait_after',after_wait)
    stops.append(row);route_report.append(dict(label=label,goal=list(current),points=points,action=str(action),wait_before=before_wait))
    (OUT/'route.json').write_text(json.dumps(route_report,indent=2),encoding='utf-8')
    u.log('GLIST_GUARD_ROUTE '+label+' '+str(points))

cells=next(a for a in actors if isinstance(a,u.GlistCellDoorControl))
office=next(a for a in actors if isinstance(a,u.GlistRoomDoor) and a.actor_has_tag('RoomDoor.Guard'))
stop('Office: cell control panel',(1640,-2710),(1640,-2774,160),u.GuardAction.CELLS,cells,after_wait=2)
stop('Office: open exit door',(1610,-2710),(1500,-2710,140),u.GuardAction.DOOR,office,after_wait=1)
for index,y in enumerate((-1784,-1252,-719)):
    via=[(1380,-2710),(1050,-2300)] if index==0 else []
    stop('Inspect cells left '+str(index+1),(1050,y),(660,y,135),after_wait=2,via=via)
    stop('Inspect cells right '+str(index+1),(1050,y),(1440,y,135),after_wait=2)
stop('Central grilles: wait 20 seconds, then tap',(1050,-285),(1050,-179,145),u.GuardAction.LIFT,lift,before_wait=20,after_wait=1)
room_plan=[('GlistRoomDoor_5',(1480,520),(1740,520),(2100,520,140)),
           ('GlistRoomDoor_1',(450,550),(450,850),(450,1100,140)),
           ('GlistRoomDoor_6',(1480,1940),(1740,1940),(2100,1940,140)),
           ('GlistRoomDoor_2',(-550,550),(-550,850),(-550,1100,140)),
           ('GlistRoomDoor_0',(-580,450),(-580,150),(-580,-50,140))]
for index,(name,approach,inside,focus) in enumerate(room_plan):
    door=by_name[name];p=door.get_actor_location();look=(p.x,p.y,140)
    if index==3:
        north=by_name['GlistRoomDoor_1'];np=north.get_actor_location()
        stop('Open north room exit',(450,850),(np.x,np.y,140),u.GuardAction.DOOR,north,after_wait=0)
    via=[(1050,330),(1050,520)] if index==0 else ([(1480,520),(1050,520)] if index==1 else ([(450,550),(450,850),(1050,1500)] if index==2 else ([(450,550)] if index==3 else [])))
    stop('Open inspection room '+str(index+1),approach,look,u.GuardAction.DOOR,door,after_wait=.8,via=via)
    stop('Inspect room '+str(index+1),inside,focus,after_wait=5)
    stop('Leave room '+str(index+1),inside,look,u.GuardAction.DOOR,door,after_wait=0)
    stop('Room threshold '+str(index+1),approach,(1050,500,140),after_wait=0)
stop('Return to office door',(1380,-2710),(1500,-2710,140),u.GuardAction.DOOR,office,after_wait=.8,
     via=[(1050,500),(1050,330),(1050,-350),(1050,-2300)])
stop('Return to office', (old_position.x,old_position.y),(1640,-2780,150),after_wait=8,via=[(1610,-2710)])
guard.set_editor_property('patrol',stops);guard.set_editor_property('repeat_from',0)
if old!=guard:assert E.destroy_actor(old)
assert snapshot()==before,'Existing scene geometry or materials changed'
assert u.get_editor_subsystem(u.LevelEditorSubsystem).save_current_level()
(OUT/'installation.json').write_text(json.dumps(dict(backup=str(backup),guard=guard.get_name(),stops=len(stops),walk_speed=speed,
    health=300,model=mesh.get_path_name(),walk_source=walk.get_path_name(),tap_source=tap.get_path_name(),created_gate=lift.get_name(),
    original_objects_preserved=len(before)),indent=2),encoding='utf-8')
u.log('GLIST_GUARD_PATROL_INSTALLED')
