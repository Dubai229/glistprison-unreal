"""Audit both active Mixamo variants; apply only using -GlistApplyContactCalibration.
Run in a separate Unreal Python commandlet; never loads or saves the prison map.
"""
import hashlib
import datetime
import shutil
import sys
from pathlib import Path
import unreal as u

root = Path(__file__).resolve().parents[1]
base = '/Game/Prison/Characters/'
pawn = u.load_asset(base + 'InmateV2/Generated/BP_Inmate_Advanced')
cdo = u.get_default_object(pawn.generated_class())
mesh = cdo.get_editor_property('mesh')
actor_scale = cdo.get_actor_scale3d().x * 1.09
inmate_scale = mesh.get_editor_property('relative_scale3d').x * actor_scale
female = u.load_asset(base + 'Mischief/Source/Mischief_Walks/SkeletalMeshes/Mischief_Walks')
# Match OnRep_CharacterVariant exactly, including the 9% actor scaling in BeginPlay.
height = u.GlistLocomotionBuilder.get_mesh_height(female)
assert height > 0, 'Mischief mesh not loaded'
capsule = cdo.get_editor_property('capsule_component')
female_scale = (capsule.get_unscaled_capsule_half_height() * 2 - 6) / max(height, 1) * actor_scale
run_speed = cdo.get_editor_property('character_movement').get_run_speed()
variants = [
    ('InmateV3/Locomotion/BS_Inmate_Directional2D', inmate_scale, run_speed),
    ('InmateCrouch/Generated/BS_CrouchDirectional', inmate_scale, 0.0),
    ('Mischief/LocomotionV2/BS_Inmate_Directional2D', female_scale, run_speed),
    ('Mischief/LocomotionV2/Crouch/BS_CrouchDirectional', female_scale, 0.0),
]
apply = '--apply' in sys.argv[1:] or '-glistapplycontactcalibration' in u.SystemLibrary.get_command_line().lower()
if apply:
    assert '-run=pythonscript' in u.SystemLibrary.get_command_line().lower(), 'Apply in an isolated Unreal Python commandlet'
maps = {p: hashlib.sha256(p.read_bytes()).digest() for p in (root / 'Content/Maps').glob('*.umap')}
u.log(f'GLIST_CONTACT_SCALES inmate={inmate_scale:.4f} mischief={female_scale:.4f} height={height:.2f} class={mesh.get_editor_property("anim_class").get_path_name()}')
for path, scale, run in variants:
    report = u.GlistLocomotionBuilder.calibrate_contact_gait(base + path, scale, False, run)
    assert report.startswith('SUCCESS'), (path, report)
if apply:
    backup = root / 'Saved/Backups' / ('ContactGait_' + datetime.datetime.now().strftime('%Y%m%d_%H%M%S'))
    for path, _, _ in variants:
        src = root / 'Content/Prison/Characters' / (path + '.uasset')
        dst = backup / (path + '.uasset')
        dst.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(src, dst)
    for path, scale, run in variants:
        report = u.GlistLocomotionBuilder.calibrate_contact_gait(base + path, scale, True, run)
        assert report.startswith('SUCCESS'), (path, report)
        u.log(f'GLIST_CONTACT_ASSET {path}: {report}')
for p, digest in maps.items():
    assert hashlib.sha256(p.read_bytes()).digest() == digest, p
u.log('GLIST_CONTACT_GAIT_COMPLETE apply=' + str(apply))
