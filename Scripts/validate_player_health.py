"""Run in a separate editor process: damage, bounds, skin persistence and spawn reset."""
import json,time,traceback,unreal as u
from pathlib import Path
root=Path(__file__).resolve().parents[1]
assert u.EditorLoadingAndSavingUtils.load_map('/Game/Maps/PrisonLayout')
u.EditorPythonScripting.set_keep_python_script_alive(True)
L=u.get_editor_subsystem(u.LevelEditorSubsystem)
start=time.monotonic();state={'phase':0,'time':0}
def finish(ok,error=''):
 (root/'Saved/player_health_test.json').write_text(json.dumps(dict(passed=ok,error=error),indent=2))
 u.log(('PLAYER_HEALTH_PASS ' if ok else 'PLAYER_HEALTH_FAIL ')+error)
 u.unregister_slate_post_tick_callback(handle)
 L.editor_request_end_play()
 u.EditorPythonScripting.set_keep_python_script_alive(False)
 u.SystemLibrary.execute_console_command(u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world(),'QUIT_EDITOR')
def tick(dt):
 try:
  now=time.monotonic()
  if now-start>75: raise AssertionError('timeout')
  world=u.get_editor_subsystem(u.UnrealEditorSubsystem).get_game_world()
  if not world:return
  pc=u.GameplayStatics.get_player_controller(world,0)
  c=u.GameplayStatics.get_player_pawn(world,0) if pc else None
  if not c and state['phase'] not in (10,11):return
  if state['phase']==0:
   assert c.health==100 and c.get_editor_property('max_health')==100
   assert u.GameplayStatics.apply_damage(c,25,pc,c,None)==25
   assert c.health==75 and abs(c.get_health_ratio()-.75)<.001
   for skin in (1,0):
    c.select_character(skin);assert c.health==75
   assert u.GameplayStatics.apply_damage(c,-20,pc,c,None)==0 and c.health==75
   assert u.GameplayStatics.apply_damage(c,250,pc,c,None)==75 and c.health==0
   assert u.GameplayStatics.apply_damage(c,25,pc,c,None)==0 and c.health==0
   c.destroy_actor()
   state.update(phase=10,time=now)
  elif state['phase']==10:
   u.GameplayStatics.get_game_mode(world).restart_player(pc)
   state.update(phase=11,time=now)
  elif state['phase']==11 and now-state['time']>.5:
   fresh=u.GameplayStatics.get_player_pawn(world,0)
   assert fresh and fresh.health==100, 'New player must start at 100 HP'
   assert u.GameplayStatics.apply_damage(fresh,25,pc,fresh,None)==25
   state.update(phase=1,time=now)
  elif state['phase']==1 and now-state['time']>.5:
   finish(True)
 except Exception: finish(False,traceback.format_exc())
handle=u.register_slate_post_tick_callback(tick)
L.editor_request_begin_play()
