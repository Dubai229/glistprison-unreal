"""Run the existing native door input/safety probe in an isolated PIE world; no map saves."""
import json,re,time
from pathlib import Path
import unreal as u
root=Path(__file__).resolve().parents[1]
args=u.SystemLibrary.get_command_line()
is_cell='GlistCellDoorTest' in args
assert ('GlistCellDoorTestKeepAlive' if is_cell else 'GlistRoomDoorTestKeepAlive') in args, 'PIE probes require their KeepAlive flag for orderly teardown.'
match=re.search(r'-abslog=(?:"([^"]+)"|(\S+))',args)
assert match
log=Path(match.group(1) or match.group(2))
assert u.EditorLoadingAndSavingUtils.load_map('/Game/Maps/PrisonLayout')
u.EditorPythonScripting.set_keep_python_script_alive(True)
cls=u.GlistCellDoorTestProbe if is_cell else u.GlistRoomDoorTestProbe
actors=u.get_editor_subsystem(u.EditorActorSubsystem)
for actor in actors.get_all_level_actors():
 if isinstance(actor,cls):actors.destroy_actor(actor)
assert actors.spawn_actor_from_class(cls,u.Vector(0,0,500))
level=u.get_editor_subsystem(u.LevelEditorSubsystem)
editor=u.get_editor_subsystem(u.UnrealEditorSubsystem)
state={'ending':False,'start':time.monotonic()}
marker='GLIST_CELL_TEST result=' if is_cell else 'GLIST_ROOM_DOOR_TEST result='
def tick(dt):
 if state['ending']:
  if not editor.get_game_world():
   u.unregister_slate_post_tick_callback(handle)
   u.EditorPythonScripting.set_keep_python_script_alive(False)
   u.SystemLibrary.execute_console_command(editor.get_editor_world(),'QUIT_EDITOR')
  return
 text=log.read_text(encoding='utf-8',errors='replace')
 if marker in text or time.monotonic()-state['start']>55:
  result={'passed':marker+'PASS' in text,'metal_sound_events':text.count('GLIST_ACTION_SOUND name=MetalGrille' if is_cell else 'GLIST_ACTION_SOUND name=MetalDoor')}
  (root/('Saved/grille_action_test.json' if is_cell else 'Saved/door_action_test.json')).write_text(json.dumps(result,indent=2))
  level.editor_request_end_play();state['ending']=True
handle=u.register_slate_post_tick_callback(tick)
level.editor_request_begin_play()
