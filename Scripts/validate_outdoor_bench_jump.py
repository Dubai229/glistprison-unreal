"""PIE validation in a separate editor process: jump onto both sides of both courtyard tables."""
import json
import time
from pathlib import Path
import unreal as u

root=Path(__file__).resolve().parents[1]
assert u.EditorLoadingAndSavingUtils.load_map('/Game/Maps/PrisonLayout')
E=u.get_editor_subsystem(u.UnrealEditorSubsystem)
L=u.get_editor_subsystem(u.LevelEditorSubsystem)
u.EditorPythonScripting.set_keep_python_script_alive(True)
state={'phase':0,'case':0,'start':time.monotonic(),'stamp':0,'peak':0,'rows':[],'quit':False}
cases=[(-820.050839,-3490.142098,1,0),(-820.050839,-3490.142098,-1,1),(-1580.050839,-3390.142098,1,0),(-1580.050839,-3390.142098,-1,1)]

def finish(ok,error=''):
    (root/'Saved/outdoor_bench_jump_test.json').write_text(json.dumps({'passed':ok,'error':error,'cases':state['rows']},indent=2))
    u.log(('OUTDOOR_BENCH_JUMP_PASS' if ok else 'OUTDOOR_BENCH_JUMP_FAIL')+' '+error)
    L.editor_request_end_play();state['quit']=True

def tick(dt):
    try:
        now=time.monotonic()
        if state['quit']:
            if not E.get_game_world():
                u.unregister_slate_post_tick_callback(handle)
                u.EditorPythonScripting.set_keep_python_script_alive(False)
                u.SystemLibrary.execute_console_command(None,'QUIT_EDITOR')
            return
        if now-state['start']>75:raise RuntimeError('Test timeout')
        world=E.get_game_world();pawn=u.GameplayStatics.get_player_pawn(world,0) if world else None
        if not pawn:return
        move=pawn.character_movement
        x,y,side,skin=cases[state['case']]
        p=pawn.get_actor_location();phase=state['phase']
        if phase==0:
            pawn.select_character(skin);pawn.request_sprint(False);move.stop_movement_immediately()
            pawn.set_actor_location(u.Vector(x,y+side*160,150),False,True)
            move.set_movement_mode(u.MovementMode.MOVE_FALLING)
            state.update(phase=1,stamp=now)
        elif phase==1 and now-state['stamp']>.9:
            assert move.movement_mode==u.MovementMode.MOVE_WALKING,'Ground spawn did not settle.'
            floor=p.z-pawn.capsule_component.get_scaled_capsule_half_height()
            assert floor<15,('Spawn is not on the ground',floor)
            state['floor']=floor;state['peak']=p.z;state['target_y']=y+side*89
            pawn.jump();pawn.request_sprint(True)
            u.GameplayStatics.get_player_controller(world,0).set_control_rotation(u.Rotator(yaw=-90 if side>0 else 90))
            state.update(phase=2,stamp=now)
        elif phase==2:
            state['peak']=max(state['peak'],p.z)
            if side*(p.y-state['target_y'])>1:pawn.move_forward(1)
            else:move.stop_movement_immediately();pawn.request_sprint(False)
            if now-state['stamp']>1.3:
                pawn.request_sprint(False);move.stop_movement_immediately()
                foot=p.z-pawn.capsule_component.get_scaled_capsule_half_height()
                assert move.movement_mode==u.MovementMode.MOVE_WALKING,('Not grounded on seat',str(p))
                assert 30<foot<80,('Did not land on the seat',foot,str(p))
                assert abs(p.y-state['target_y'])<12,('Stopped before the seat',str(p),state['target_y'])
                state['base']=p;state['rows'].append({'table':state['case']//2+1,'side':side,'skin':skin,'ground_to_seat':foot-state['floor'],'foot_z':foot})
                state.update(phase=3,stamp=now)
        elif phase==3 and now-state['stamp']>.8:
            assert (p-state['base']).length()<3,'Character slid off the seat while idle.'
            pawn.jump();state['peak']=p.z;state.update(phase=4,stamp=now)
        elif phase==4:
            state['peak']=max(state['peak'],p.z)
            if now-state['stamp']>1.4:
                assert state['peak']-state['base'].z>35,'Repeat jump did not rise.'
                assert move.movement_mode==u.MovementMode.MOVE_WALKING,'Repeat jump did not land.'
                assert (p-state['base']).length()<4,('Slid after repeat jump',str(p),str(state['base']))
                state['rows'][-1]['repeat_jump_height']=state['peak']-state['base'].z
                state['case']+=1
                if state['case']==len(cases):finish(True)
                else:state.update(phase=0,stamp=now)
    except Exception as error:finish(False,repr(error))

handle=u.register_slate_post_tick_callback(tick)
L.editor_request_begin_play()
