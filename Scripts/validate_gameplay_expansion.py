"""Exercise the saved table and real prop collisions in an isolated PIE world without saving the map."""
from pathlib import Path
import unreal as u,time,json,traceback
root=Path(__file__).resolve().parents[1]
u.EditorLoadingAndSavingUtils.load_map('/Game/Maps/PrisonLayout')
u.EditorPythonScripting.set_keep_python_script_alive(True)
E=u.get_editor_subsystem(u.UnrealEditorSubsystem);L=u.get_editor_subsystem(u.LevelEditorSubsystem)
s=dict(phase=0,elapsed=0,start=time.monotonic(),ending=False,rows=[])
def advance(phase):s.update(phase=phase,elapsed=0)
def finish(ok,error=''):
 (root/'Saved/gameplay_expansion.json').write_text(json.dumps(dict(passed=ok,error=error,rows=s['rows']),indent=2))
 u.log(('GAMEPLAY_EXPANSION_PASS ' if ok else 'GAMEPLAY_EXPANSION_FAIL ')+error);L.editor_request_end_play();s['ending']=True
def tick(dt):
 try:
  w=E.get_game_world();s['elapsed']+=min(dt,.1);t=s['elapsed']
  if s['ending']:
   if not w:u.unregister_slate_post_tick_callback(handle);u.EditorPythonScripting.set_keep_python_script_alive(False);u.SystemLibrary.execute_console_command(E.get_editor_world(),'QUIT_EDITOR')
   return
  if time.monotonic()-s['start']>180:raise AssertionError('timeout')
  c=u.GameplayStatics.get_player_pawn(w,0) if w else None
  if not c:return
  pc=u.GameplayStatics.get_player_controller(w,0)
  if s['phase']==0 and t>1:
   pools=u.GameplayStatics.get_all_actors_of_class(w,u.GlistBilliards);assert len(pools)==1,'pool not created'
   s['pool']=pools[0];pool=pools[0];table=pool.get_editor_property('table');s['table']=table
   bodies=[]
   for a in u.GameplayStatics.get_all_actors_of_class(w,u.StaticMeshActor):
    for p in a.get_components_by_class(u.BoxComponent):
     if p.get_name()=='LoosePropBody':bodies.append(p)
   assert len(bodies)>20,'loose books/props missing'
   body=next(p for p in bodies if 'book' in p.get_owner().get_component_by_class(u.StaticMeshComponent).static_mesh.get_path_name().lower())
   assert body.get_mass()>=.7
   start=body.get_world_location();body.set_world_location(start+u.Vector(0,0,90),False,True);body.set_simulate_physics(True);body.wake_rigid_body();body.add_impulse(u.Vector(120,0,30),'None',True);s['prop']=body;s['prop_start']=start
   pos=table.get_world_location()+table.get_right_vector()*190+u.Vector(0,0,80)
   c.set_actor_location(pos,False,True);c.character_movement.stop_movement_immediately()
   s['rows'].append(dict(test='physical_props',count=len(bodies),mass=body.get_mass()));advance(1)
  elif s['phase']==1 and t>2:
   pool=s['pool'];assert pool.can_play(c),'table approach blocked';pool.play(c);assert pool.is_playing()
   s['rows'].append(dict(test='enter_pool',passed=True));advance(2)
  elif s['phase']==2 and t>.8:
   cam=s['pool'].get_component_by_class(u.CameraComponent)
   u.log('POOL_VIEW_CAMERA '+str(cam.get_world_location())+' '+str(cam.get_world_rotation())+' actual='+str(pc.player_camera_manager.get_camera_location()))
   u.SystemLibrary.execute_console_command(w,'shot showui filename='+str(root/'Saved/Pool_Aiming.png').replace('\\','/'))
   s['pool'].strike(0,.95);assert s['pool'].is_moving();advance(3)
  elif s['phase']==3:
   if 'GlistPoolViewOnly' in u.SystemLibrary.get_command_line() and t>.3:finish(True);return
   if t>.5 and t<.7:u.SystemLibrary.execute_console_command(w,'shot showui filename='+str(root/'Saved/Pool_Break.png').replace('\\','/'))
   if not s['pool'].is_moving():
    s['rows'].append(dict(test='break_settled',turn=s['pool'].get_turn(),score=[s['pool'].get_score(0),s['pool'].get_score(1)]))
    if s['pool'].get_turn()==0:s['pool'].strike(180,.18);advance(31)
    else:advance(4)
  elif s['phase']==31 and not s['pool'].is_moving():
   assert s['pool'].get_turn()==1,'a missed shot did not pass the turn';advance(4)
  elif s['phase']==4:
   if t>2:raise AssertionError('bot did not take its turn')
   if s['pool'].is_moving():
    s['rows'].append(dict(test='bot_turn',moving=s['pool'].is_moving(),turn=s['pool'].get_turn()));s['pool'].leave();assert not s['pool'].is_playing();assert pc.get_view_target()==c;advance(5)
  elif s['phase']==5 and t>.4:
   assert (s['prop'].get_world_location()-s['prop_start']).length()>1,'book did not move'
   finish(True)
 except Exception:finish(False,traceback.format_exc())
handle=u.register_slate_post_tick_callback(tick);L.editor_request_begin_play()
