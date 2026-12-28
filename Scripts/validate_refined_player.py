"""Real movement contacts, silent jumps, and first-person shoe captures in isolated PIE."""
import json,time,traceback,re
from pathlib import Path
import unreal as u
root=Path(__file__).resolve().parents[1]
out=root/'Saved/Refinement';out.mkdir(exist_ok=True)
args=u.SystemLibrary.get_command_line();match=re.search(r'-abslog=(?:"([^"]+)"|(\S+))',args)
log=Path(match.group(1) or match.group(2))
assert u.EditorLoadingAndSavingUtils.load_map('/Game/Maps/PrisonLayout')
u.EditorPythonScripting.set_keep_python_script_alive(True)
level=u.get_editor_subsystem(u.LevelEditorSubsystem);editor=u.get_editor_subsystem(u.UnrealEditorSubsystem)
s={'phase':0,'time':0,'start':time.monotonic(),'ending':False,'rows':[],'phase_elapsed':0}
def finish(ok,error=''):
 (out/'player_actions.json').write_text(json.dumps(dict(passed=ok,error=error,rows=s['rows']),indent=2))
 u.log(('REFINED_PLAYER_PASS ' if ok else 'REFINED_PLAYER_FAIL ')+error)
 level.editor_request_end_play();s['ending']=True
def advance(phase):s.update(phase=phase,time=time.monotonic(),phase_elapsed=0)
def tick(dt):
 try:
  world=editor.get_game_world();now=time.monotonic();s['phase_elapsed']+=min(dt,.04);elapsed=s['phase_elapsed']
  if s['ending']:
   if not world:
    u.unregister_slate_post_tick_callback(handle);u.EditorPythonScripting.set_keep_python_script_alive(False)
    u.SystemLibrary.execute_console_command(editor.get_editor_world(),'QUIT_EDITOR')
   return
  if now-s['start']>120:raise AssertionError('timeout')
  c=u.GameplayStatics.get_player_pawn(world,0) if world else None
  if not c:return
  pc=u.GameplayStatics.get_player_controller(world,0);move=c.character_movement
  text=log.read_text(encoding='utf-8',errors='replace')
  if s['phase']==0:
   grids=list(u.GameplayStatics.get_all_actors_with_tag(world,'CellRelease.Collision'))
   assert grids,'no metal grille collision found'
   actor=grids[0];center,extent=actor.get_actor_bounds(False)
   normal=u.Vector(1,0,0) if extent.x<extent.y else u.Vector(0,1,0)
   position=center+normal*75;position.z=center.z-extent.z+c.capsule_component.get_scaled_capsule_half_height()+5
   c.set_actor_location(position,False,True);move.set_movement_mode(u.MovementMode.MOVE_FALLING)
   pc.set_control_rotation((-normal).rotator());s['rows'].append(dict(target=actor.get_name(),position=list(position.to_tuple())))
   advance(1)
  elif s['phase']==1 and elapsed>.8:
   assert move.is_moving_on_ground();c.set_editor_property('stamina',90)
   s['voice_before']=text.count('GLIST_ACTION_SOUND name=MaleEffort');c.jump();advance(2)
  elif s['phase']==2:
   c.move_forward(1)
   if elapsed>.18:c.stop_jumping()
   if elapsed>1.7:
    assert text.count('GLIST_ACTION_SOUND name=MaleEffort')==s['voice_before'],'full stamina produced an effort'
    assert 'GLIST_ACTION_SOUND name=MetalImpact' in text,'jump into metal had no impact sound'
    s['rows'].append(dict(test='metal_contact_and_full_stamina',passed=True))
    move.stop_movement_immediately();pc.set_control_rotation(u.Rotator(pitch=-75,yaw=c.get_actor_rotation().yaw,roll=0));advance(3)
  elif s['phase']==3 and elapsed>.3:
   assert c.mesh.get_editor_property('owner_no_see'),'full first-person body should be hidden'
   shoes=[p for p in c.get_components_by_class(u.StaticMeshComponent) if p.get_name() in ('FirstPersonLeftShoe','FirstPersonRightShoe')]
   assert len(shoes)==2 and all(p.is_visible() for p in shoes),'shoe edges missing'
   u.SystemLibrary.execute_console_command(world,'shot showui filename='+str(out/'FirstPersonMale.png').replace('\\','/'))
   advance(33)
  elif s['phase']==33 and elapsed>.3:
   c.set_editor_property('stamina',25);s['voice_before']=text.count('GLIST_ACTION_SOUND name=MaleEffort');c.jump();advance(4)
  elif s['phase']==4:
   if elapsed>.18:c.stop_jumping()
   if elapsed>1.6:
    assert text.count('GLIST_ACTION_SOUND name=MaleEffort')==s['voice_before'],'jump produced an unwanted voice'
    s['rows'].append(dict(test='low_stamina_jump_is_silent',passed=True));c.select_character(1);advance(5)
  elif s['phase']==5 and elapsed>.4:
   u.SystemLibrary.execute_console_command(world,'shot showui filename='+str(out/'FirstPersonFemale.png').replace('\\','/'))
   advance(55)
  elif s['phase']==55 and elapsed>.3:
   c.set_editor_property('stamina',25);s['female_voice_before']=text.count('GLIST_ACTION_SOUND name=FemaleEffort');c.jump();advance(56)
  elif s['phase']==56:
   if elapsed>.18:c.stop_jumping()
   if elapsed>1.6:
    assert text.count('GLIST_ACTION_SOUND name=FemaleEffort')==s['female_voice_before'],'female jump produced an unwanted voice'
    s['rows'].append(dict(test='female_low_stamina_jump_is_silent',passed=True));advance(57)
  elif s['phase']==57:
   waters=u.GameplayStatics.get_all_actors_of_class(world,u.GlistLaundryWater);assert waters
   c.set_actor_location(waters[0].get_actor_location()+u.Vector(0,0,240),False,True)
   move.stop_movement_immediately();move.set_movement_mode(u.MovementMode.MOVE_FALLING);advance(6)
  elif s['phase']==6 and elapsed>1.6:
   assert 'GLIST_ACTION_SOUND name=LandWater' in text,'landing in a puddle used no water sound'
   s['rows'].append(dict(test='puddle_landing',passed=True));finish(True)
 except Exception:finish(False,traceback.format_exc())
handle=u.register_slate_post_tick_callback(tick)
level.editor_request_begin_play()
