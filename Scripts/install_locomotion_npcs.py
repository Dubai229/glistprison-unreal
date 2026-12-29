"""Extend the saved locomotion arena in an isolated Unreal Python commandlet."""

import datetime
import shutil
from pathlib import Path

import unreal as u

MAP = '/Game/Tests/LocomotionV3Validation'
ROOT = Path(__file__).resolve().parents[1]
assert '-run=pythonscript' in u.SystemLibrary.get_command_line().lower()
source = ROOT / 'Content/Tests/LocomotionV3Validation.umap'
backup = ROOT / 'Saved/Backups' / ('LocomotionNPC_' + datetime.datetime.now().strftime('%Y%m%d_%H%M%S_%f'))
backup.mkdir(parents=True)
shutil.copy2(source, backup / source.name)

world = u.EditorLoadingAndSavingUtils.load_map(MAP)
assert world and world.get_outermost().get_name() == MAP
editor = u.get_editor_subsystem(u.EditorActorSubsystem)
placed = {actor.get_actor_label(): actor for actor in editor.get_all_level_actors()}
pawn_class = u.load_class(None, '/Game/Prison/Characters/InmateV2/Generated/BP_Inmate_Advanced.BP_Inmate_Advanced_C')
assert pawn_class

volume_label = 'NPC course NavMesh bounds'
volume = placed.get(volume_label)
if not volume:
    volume = editor.spawn_actor_from_class(u.NavMeshBoundsVolume, u.Vector(1225, 0, 100))
    volume.set_actor_label(volume_label)
    volume.set_actor_scale3d(u.Vector(26, 9, 4))

for variant, name, lane in ((0, 'Inmate', -125), (1, 'Mischief', 125)):
    label = f'NPC Locomotion - {name}'
    pawn = placed.get(label)
    if not pawn:
        pawn = editor.spawn_actor_from_class(pawn_class, u.Vector(1250, lane, 100))
        pawn.set_actor_label(label)
        pawn.set_actor_location(u.Vector(1250, lane, 100), False, True)
    pawn.set_editor_property('character_variant', variant)
    pawn.set_editor_property('auto_possess_player', u.AutoReceiveInput.DISABLED)
    pawn.set_editor_property('ai_controller_class', u.GlistLocomotionNPCController)
    pawn.set_editor_property('auto_possess_ai', u.AutoPossessAI.PLACED_IN_WORLD)
    pawn.get_editor_property('capsule_component').set_editor_property('can_ever_affect_navigation', False)

assert u.GlistLocomotionBuilder.build_validation_navigation(volume), 'Could not build NavMesh across floor and ramp'
assert u.EditorLoadingAndSavingUtils.save_map(world, MAP)
u.log('GLIST_NPC_MAP_READY ' + MAP)
