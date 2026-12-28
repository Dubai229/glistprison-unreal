"""Prove that a real character sweep wakes and pushes a saved metal bin, without map writes."""
import unreal as u,time,traceback,json
from pathlib import Path
root=Path(__file__).resolve().parents[1]
u.EditorLoadingAndSavingUtils.load_map('/Game/Maps/PrisonLayout')
u.EditorPythonScripting.set_keep_python_script_alive(True)
E=u.get_editor_subsystem(u.UnrealEditorSubsystem);L=u.get_editor_subsystem(u.LevelEditorSubsystem)
s=dict(phase=0,elapsed=0,start=time.monotonic(),ending=False)
def finish(ok,error=''):
 (root/'Saved/prop_push.json').write_text(json.dumps(dict(passed=ok,error=error,actor=s.get('actor','')),indent=2));u.log(('PROP_PUSH_PASS ' if ok else 'PROP_PUSH_FAIL ')+error)
 L.editor_request_end_play();s['ending']=True
def tick(dt):
 try:
  w=E.get_game_world();s['elapsed']+=min(dt,.05);t=s['elapsed']
  if s['ending']:
   if not w:u.unregister_slate_post_tick_callback(handle);u.EditorPythonScripting.set_keep_python_script_alive(False);u.SystemLibrary.execute_console_command(E.get_editor_world(),'QUIT_EDITOR')
   return
  if time.monotonic()-s['start']>90:raise AssertionError('timeout')
  c=u.GameplayStatics.get_player_pawn(w,0) if w else None
  if not c:return
  if s['phase']==0 and t>1:
   candidates=[]
   for a in u.GameplayStatics.get_all_actors_of_class(w,u.StaticMeshActor):
    m=a.get_component_by_class(u.StaticMeshComponent)
    if not m or not m.static_mesh:continue
    name=m.static_mesh.get_name().lower()
    if ('trash' in name or 'sm_bin' in name):
     body=next((p for p in a.get_components_by_class(u.BoxComponent) if p.get_name()=='LoosePropBody'),None)
     if body and body.get_world_location().z<100:candidates.append(body)
   assert candidates,'metal bin body missing'
   body=candidates[-1];s['body']=body;s['actor']=body.get_owner().get_name();s['before']=body.get_world_location()
   assert not body.is_simulating_physics(),'untouched bin should remain in authored placement'
   position=body.get_world_location()+u.Vector(body.get_scaled_box_extent().x+70,0,120)
   c.set_actor_location(position,False,True);c.character_movement.stop_movement_immediately();c.character_movement.set_movement_mode(u.MovementMode.MOVE_FALLING)
   pc=u.GameplayStatics.get_player_controller(w,0);pc.set_control_rotation(u.Rotator(yaw=180));s.update(phase=1,elapsed=0)
  elif s['phase']==1:
   if t>1:c.move_forward(1)
   if t>3:
    assert s['body'].is_simulating_physics(),'character contact did not activate physics'
    assert (s['body'].get_world_location()-s['before']).length()>2,'contact did not move the bin'
    finish(True)
 except Exception:finish(False,traceback.format_exc())
handle=u.register_slate_post_tick_callback(tick);L.editor_request_begin_play()
