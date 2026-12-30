"""Exercise the saved guard in an isolated offscreen PIE world; never save the review world."""
import json
import time
import traceback
from pathlib import Path
import unreal as u

ROOT=Path(__file__).resolve().parents[1];OUT=ROOT/'Saved/GuardPatrol';OUT.mkdir(parents=True,exist_ok=True)
assert u.EditorLoadingAndSavingUtils.load_map('/Game/Maps/PrisonLayout')
u.EditorPythonScripting.set_keep_python_script_alive(True)
editor=u.get_editor_subsystem(u.UnrealEditorSubsystem);levels=u.get_editor_subsystem(u.LevelEditorSubsystem)
camera=u.get_editor_subsystem(u.EditorActorSubsystem).spawn_actor_from_class(u.CameraActor,u.Vector(1700,-2760,180),u.Rotator())
camera.tags=['GuardPatrol.ReviewCamera'];camera.camera_component.set_field_of_view(80)
capture_actor=u.get_editor_subsystem(u.EditorActorSubsystem).spawn_actor_from_class(u.SceneCapture2D,u.Vector(1700,-2760,180),u.Rotator())
capture_actor.tags=['GuardPatrol.ReviewCapture']
capture_component=capture_actor.get_component_by_class(u.SceneCaptureComponent2D)
capture_component.set_editor_property('capture_every_frame',False)
capture_component.set_editor_property('capture_on_movement',False)
capture_component.set_editor_property('always_persist_rendering_state',True)
capture_component.set_editor_property('capture_source',u.SceneCaptureSource.SCS_FINAL_COLOR_LDR)
capture_component.set_editor_property('fov_angle',80)
state=dict(start=time.monotonic(),phase=0,ending=False,captures=[],walk=False,tap=False,health=False)

def finish(passed,error=''):
    report={k:v for k,v in state.items() if k not in ('guard','camera','pc','start','ending','capture_actor','render_target')}
    report.update(passed=passed,error=error)
    (OUT/'visual-validation.json').write_text(json.dumps(report,indent=2),encoding='utf-8')
    u.log(('GLIST_GUARD_VISUAL_PASS ' if passed else 'GLIST_GUARD_VISUAL_FAIL ')+error)
    levels.editor_request_end_play();state['ending']=True

def capture(world,name,position,target):
    cam=state['camera'];cam.set_actor_location(u.Vector(*position),False,True)
    cam.set_actor_rotation(u.MathLibrary.find_look_at_rotation(cam.get_actor_location(),target),False)
    cap=state['capture_actor'];cap.set_actor_location(cam.get_actor_location(),False,True);cap.set_actor_rotation(cam.get_actor_rotation(),False)
    state['queued_capture']=[name,4]

def tick(dt):
    try:
        world=editor.get_game_world()
        if state['ending']:
            if not world:
                for key in ('guard','camera','pc','capture_actor','render_target'):state.pop(key,None)
                u.unregister_slate_post_tick_callback(handle);u.EditorPythonScripting.set_keep_python_script_alive(False)
                u.SystemLibrary.execute_console_command(editor.get_editor_world(),'QUIT_EDITOR')
            return
        if time.monotonic()-state['start']>180:raise AssertionError('Guard visual validation timed out')
        if not world:return
        pc=u.GameplayStatics.get_player_controller(world,0)
        if not pc:return
        if state.get('queued_capture'):
            component=state['capture_actor'].get_component_by_class(u.SceneCaptureComponent2D)
            component.capture_scene()
            state['queued_capture'][1]-=1
            if state['queued_capture'][1]<=0:
                name=state['queued_capture'][0]
                state['capture_after']=time.time()
                u.RenderingLibrary.export_render_target(world,state['render_target'],str(OUT),name+'.png')
                state['captures'].append(name);state['queued_capture']=None
        if state['phase']==0:
            guards=u.GameplayStatics.get_all_actors_of_class(world,u.GlistGuard);assert len(guards)==1
            guard=guards[0];assert guard.health==300
            assert guard.mesh.get_anim_instance().get_class().get_name().startswith('ABP_OfficeGuard')
            state.update(guard=guard,pc=pc,camera=u.GameplayStatics.get_all_actors_with_tag(world,'GuardPatrol.ReviewCamera')[0],phase=1)
            state['capture_actor']=u.GameplayStatics.get_all_actors_with_tag(world,'GuardPatrol.ReviewCapture')[0]
            state['render_target']=u.RenderingLibrary.create_render_target2d(world,1140,830,u.TextureRenderTargetFormat.RTF_RGBA8)
            state['capture_actor'].get_component_by_class(u.SceneCaptureComponent2D).set_editor_property('texture_target',state['render_target'])
            pc.set_view_target_with_blend(state['camera'],0)
            pawn=u.GameplayStatics.get_player_pawn(world,0)
            if pawn:pawn.set_actor_hidden_in_game(True)
            u.SystemLibrary.execute_console_command(world,'r.ScreenPercentage 100')
        guard=state['guard'];p=guard.get_actor_location()
        if state['phase']==1 and u.GameplayStatics.get_time_seconds(world)>.65:
            state['initial_feet']={name:list(guard.mesh.get_socket_location(name).to_tuple()) for name in ('mixamorig_LeftFoot','mixamorig_RightFoot','mixamorig_LeftToeBase','mixamorig_RightToeBase')}
            capture(world,'GuardIdle',(1700,-2760,180),p)
            state['phase']=2
        elif state['phase']==2 and guard.get_velocity().length()>20:
            state['walk']=True
            capture(world,'GuardWalk',(1560,-2750,175),p)
            state['phase']=3
        elif state['phase']==3 and guard.is_tapping() and guard.get_tap_time()>.85:
            state['tap']=True
            hand=guard.mesh.get_socket_location('mixamorig_RightHand')
            state['tap_hand']=list(hand.to_tuple());state['tap_hand_distance']=(hand-u.Vector(1640,-2774,160)).length()
            capture(world,'GuardPanelTap',(1810,-2710,180),u.Vector(1640,-2774,150))
            state['phase']=4
        elif state['phase']==4:
            cells=u.GameplayStatics.get_all_actors_of_class(world,u.GlistCellDoorControl)[0]
            # Cell motion is observed through its actual grille geometry in the native full-route test.
            if guard.stop_index>=2 and p.x<1440:
                state['left_office']=True
                assert u.GameplayStatics.apply_damage(guard,75,pc,guard,None)==75
                assert guard.health==225
                assert u.GameplayStatics.apply_damage(guard,-20,pc,guard,None)==0 and guard.health==225
                state['health']=True
                assert u.GameplayStatics.apply_damage(guard,1000,pc,guard,None)==225 and guard.health==0
                assert u.GameplayStatics.apply_damage(guard,1,pc,guard,None)==0
                assert all(list(OUT.glob(name+'*.png')) for name in state['captures'])
                finish(True)
    except Exception:finish(False,traceback.format_exc())

handle=u.register_slate_post_tick_callback(tick);levels.editor_request_begin_play()
