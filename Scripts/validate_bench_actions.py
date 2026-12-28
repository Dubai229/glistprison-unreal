"""Separate PIE process: both skins, ordinary/loaded release, remounting, walking and jumping."""
import json,time,traceback,unreal as u
from pathlib import Path
root=Path(__file__).resolve().parents[1]
assert u.EditorLoadingAndSavingUtils.load_map('/Game/Maps/PrisonLayout')
L=u.get_editor_subsystem(u.LevelEditorSubsystem);E=u.get_editor_subsystem(u.UnrealEditorSubsystem)
u.EditorPythonScripting.set_keep_python_script_alive(True)
cases=[(0,'idle'),(0,'press'),(1,'idle'),(1,'press')]
state={'phase':0,'case':0,'time':0,'start':time.monotonic(),'rows':[],'quit':False,'tap':0}
def prop(obj,*names):
 for name in names:
  try:return obj.get_editor_property(name)
  except Exception:pass
 return None
def snap(c,label):
 mesh=c.get_editor_property('mesh');anim=mesh.get_anim_instance()
 hips=mesh.get_socket_location('mixamorig_Hips')
 return dict(bones={n:list(mesh.get_socket_location('mixamorig_'+n).to_tuple()) for n in ('Hips','Spine2','LeftUpLeg','RightUpLeg','LeftLeg','RightLeg','LeftFoot','RightFoot','LeftHand','RightHand','LeftHandMiddle1','RightHandMiddle1')},label=label,skin=cases[state['case']][0],cycle=cases[state['case']][1],
  on_bar=bool(prop(anim,'bOnPullUpBar','on_pull_up_bar','b_on_pull_up_bar')),
  mode=str(c.character_movement.movement_mode),
  torso_z=mesh.get_socket_location('mixamorig_Head').z-hips.z,
  hand_z=[mesh.get_socket_location('mixamorig_'+s+'Hand').z-hips.z for s in ('Left','Right')],
  first_person=prop(c,'bFirstPerson','first_person','b_first_person'))
def finish(ok,error=''):
 (root/'Saved/bench_actions_test.json').write_text(json.dumps(dict(passed=ok,error=error,rows=state['rows']),indent=2))
 u.log(('BENCH_RELEASE_PASS ' if ok else 'BENCH_RELEASE_FAIL ')+error)
 L.editor_request_end_play();state['quit']=True
def tick(dt):
 try:
  now=time.monotonic();world=E.get_game_world()
  if state['quit']:
   if not world:
    u.unregister_slate_post_tick_callback(handle);u.EditorPythonScripting.set_keep_python_script_alive(False)
    u.SystemLibrary.execute_console_command(E.get_editor_world(),'QUIT_EDITOR')
   return
  if now-state['start']>90:raise AssertionError('timeout')
  c=u.GameplayStatics.get_player_pawn(world,0) if world else None
  if not c:return
  pc=u.GameplayStatics.get_player_controller(world,0);move=c.character_movement
  benches=u.GameplayStatics.get_all_actors_of_class(world,u.GlistBenchPress)
  assert benches,'bench missing'
  b=benches[0];skin,cycle=cases[state['case']];elapsed=now-state['time']
  if state['phase']==0:
   c.select_character(skin)
   approach=b.get_actor_right_vector()*105+b.get_actor_forward_vector()*45
   state['away']=approach.rotator()
   c.set_actor_location(b.get_actor_location()+approach+u.Vector(0,0,35),False,True)
   move.stop_movement_immediately();move.set_movement_mode(u.MovementMode.MOVE_FALLING)
   pc.set_control_rotation((-approach).rotator())
   state.update(phase=1,time=now)
  elif state['phase']==1 and elapsed>1:
   assert move.is_moving_on_ground(),'approach not grounded'
   row=snap(c,'before');state['rows'].append(row);state['view']=row['first_person']
   pc.set_control_rotation((b.get_actor_location()-c.get_actor_location()).rotator())
   c.call_method('ServerInteract',(b,pc.get_control_rotation()))
   state.update(phase=2,time=now,tap=0)
  elif state['phase']==2:
   if elapsed<.4:return
   assert snap(c,'check')['on_bar'] and move.movement_mode==u.MovementMode.MOVE_NONE,'did not mount'
   if cycle=='press' and now-state['tap']>.15:
    c.call_method('ServerSetPullUpGrip',(True,));c.call_method('ServerTapPullUp');state['tap']=now
   if elapsed>(2.3 if cycle=='press' else 1.2):
    state['rows'].append(snap(c,'mounted')); state['rows'].append({'bar':list(next(p for p in b.get_attach_parent_actor().get_components_by_class(u.SceneComponent) if p.get_name()=='BarbellMesh').get_world_location().to_tuple()),'bench_rotation':str(b.get_actor_rotation())})
    c.call_method('ServerSetPullUpGrip',(False,));c.interact();state.update(phase=3,time=now)
  elif state['phase']==3 and elapsed>.45:
   row=snap(c,'released');state['rows'].append(row)
   assert not row['on_bar'] and move.is_moving_on_ground(),row
   assert row['first_person']==state['view'],'camera mode not restored'
   if row['first_person']:c.toggle_view()
   state.update(phase=32,time=now)
  elif state['phase']==32 and elapsed>.3:
   row=snap(c,'released_visible_pose');state['rows'].append(row)
   assert row['torso_z']>45 and max(row['hand_z'])<28,row
   pc.set_control_rotation(c.get_actor_rotation()); state.update(phase=30,time=now)
  elif state['phase']==30 and elapsed>1.5:
   state['idle_pose']=c.mesh.get_socket_location('mixamorig_Spine2');state.update(phase=31,time=now)
  elif state['phase']==31 and elapsed>.7:
   motion=(c.mesh.get_socket_location('mixamorig_Spine2')-state['idle_pose']).length()
   state['rows'].append(dict(label='live_idle',skin=skin,motion_cm=motion))
   assert motion>.005, 'idle animation has frozen'
   if state['view']:c.toggle_view()
   pc.set_control_rotation(state['away']);state['position']=c.get_actor_location()
   state.update(phase=4,time=now)
  elif state['phase']==4:
   c.move_forward(1.)
   if elapsed>.65:
    assert (c.get_actor_location()-state['position']).length()>15,'movement did not recover'
    move.stop_movement_immediately();c.jump()
    state.update(phase=5,time=now,base_z=c.get_actor_location().z,peak=c.get_actor_location().z)
  elif state['phase']==5:
   state['peak']=max(state['peak'],c.get_actor_location().z)
   if elapsed>.15:c.stop_jumping()
   if elapsed>1.5:
    assert state['peak']-state['base_z']>35 and move.is_moving_on_ground(),'jump did not recover'
    state['rows'].append(snap(c,'walk_and_jump_recovered'))
    state['case']+=1
    if state['case']==len(cases):finish(True)
    else:state.update(phase=0,time=now)
 except Exception:finish(False,traceback.format_exc())
handle=u.register_slate_post_tick_callback(tick)
L.editor_request_begin_play()
