"""Read-only PIE locomotion measurement on the existing isolated test map.

Run with `py D:/glistprison/Scripts/verify_contact_pie.py baseline` in the editor.
Uses two variants sequentially and never modifies or saves a map.
"""
import json
import math
import sys
import time
from pathlib import Path
import unreal as u

root = Path(__file__).resolve().parents[1]
label = sys.argv[1] if len(sys.argv)>1 else 'calibrated'
assert label in ('baseline', 'calibrated', 'network')
level = u.get_editor_subsystem(u.LevelEditorSubsystem)
editor = u.get_editor_subsystem(u.UnrealEditorSubsystem)
assert not level.is_in_play_in_editor()
assert 'LocomotionV3Validation' in editor.get_editor_world().get_path_name(), 'Open the isolated LocomotionV3Validation map first'

phases = [('idle',.7,0,0,False), ('walk',1.8,1,0,False), ('brake_walk',.7,0,0,False),
          ('run',1.8,1,0,True), ('reverse',1.4,-1,0,False), ('strafe',1.5,0,1,False),
          ('brake',.8,0,0,False), ('turn',.7,0,0,False), ('crouch',1.8,1,0,False), ('rest',.7,0,0,False)]
feet = ('mixamorig_LeftFoot','mixamorig_RightFoot')
curves = ('FootPlant_L','FootPlant_R')
records = []
states = {}
start_wall = time.monotonic()
handle = None

def finish(error=None):
    u.unregister_slate_post_tick_callback(handle)
    target = root / 'Saved' / ('contact_pie_' + label + '.json')
    target.write_text(json.dumps({'label':label,'rows':records,'error':error},indent=2),encoding='utf-8')
    if level.is_in_play_in_editor(): level.editor_request_end_play()
    u.log('GLIST_CONTACT_PIE_COMPLETE '+str(target)+' rows='+str(len(records))+' error='+str(error))

def tick(delta):
    try:
        if time.monotonic()-start_wall>95: return finish('timeout')
        worlds = u.EditorLevelLibrary.get_pie_worlds(False) if label=='network' else [editor.get_game_world()]
        worlds = [w for w in worlds if w]
        if not worlds or (label=='network' and len(worlds)<2): return
        for wi,world in enumerate(worlds):
            key=world.get_path_name()
            state=states.setdefault(key,dict(index=0,variant=wi%2 if label=='network' else 0,t0=None,previous=None,done=False,init=False))
            if state['done']: continue
            pawn=u.GameplayStatics.get_player_pawn(world,0)
            pc=u.GameplayStatics.get_player_controller(world,0)
            if not pawn or not pc or not pawn.is_locally_controlled() or not isinstance(pawn,u.GlistCharacter): continue
            if pawn.get_editor_property('character_variant')!=state['variant']:
                pawn.select_character(state['variant']); continue
            now=u.GameplayStatics.get_time_seconds(world)
            if not state['init']:
                pc.set_control_rotation(u.Rotator(yaw=0)); state['init']=True
            if state['t0'] is None: state['t0']=now
            index=state['index']; name,duration,x,y,sprint=phases[index]
            if now-state['t0']>=duration:
                if name=='crouch': pawn.un_crouch()
                state.update(index=index+1,t0=now,previous=None)
                if index+1>=len(phases):
                    pawn.request_sprint(False); pawn.un_crouch()
                    if label!='network' and state['variant']==0:
                        state.update(index=0,variant=1,t0=None,init=False)
                    else: state['done']=True
                    continue
                index+=1; name,duration,x,y,sprint=phases[index]
                if name=='turn': pc.set_control_rotation(u.Rotator(yaw=90))
                if name=='crouch': pawn.crouch()
            pawn.request_sprint(sprint)
            if x: pawn.move_forward(x)
            if y: pawn.move_right(y)
            mesh=pawn.get_editor_property('mesh'); anim=mesh.get_anim_instance()
            if not anim or not isinstance(anim,u.GlistAnimInstance): continue
            speed=pawn.get_velocity().length2d() if hasattr(pawn.get_velocity(),'length2d') else math.hypot(pawn.get_velocity().x,pawn.get_velocity().y)
            positions=[mesh.get_socket_location(f) for f in feet]
            weights=[anim.get_curve_value(c) for c in curves]
            prior=state['previous']; drift=[]
            if prior and 0<now-prior[0]<.15:
                for i in range(2):
                    if min(weights[i],prior[2][i])>.8 and speed>30:
                        drift.append(math.hypot(positions[i].x-prior[1][i].x,positions[i].y-prior[1][i].y)/(now-prior[0]))
            state['previous']=(now,positions,weights)
            remotes=[]
            if label=='network':
                for other in u.GameplayStatics.get_all_actors_of_class(world,u.GlistCharacter):
                    if other==pawn or not other.get_editor_property('player_state'): continue
                    oa=other.get_editor_property('mesh').get_anim_instance()
                    if isinstance(oa,u.GlistAnimInstance): remotes.append([other.get_velocity().length(),oa.get_editor_property('speed')])
            turn = anim.get_editor_property('turn_left') or anim.get_editor_property('turn_right')
            records.append(dict(world=wi,variant=state['variant'],phase=name,t=round(now,4),speed=speed,rate=anim.get_editor_property('playback_rate'),ground=anim.get_editor_property('ground'),crouch=anim.get_editor_property('crouched'),turn=turn,weights=weights,drift=drift,remotes=remotes))
        if states and all(s['done'] for s in states.values()): finish()
    except Exception as exc:
        u.log_error('GLIST_CONTACT_PIE_ERROR '+repr(exc)); finish(repr(exc))

handle=u.register_slate_post_tick_callback(tick)
level.editor_request_begin_play()
