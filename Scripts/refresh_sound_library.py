"""Index the local footstep pack and reveal playable Sound Cues in the Content Browser."""
import json
from collections import Counter
from pathlib import Path
import unreal as u

root = Path(__file__).resolve().parents[1]
folder = '/Game/TWSFX_FS_Ultimate1'
assert (root/'Content/TWSFX_FS_Ultimate1').is_dir(), 'Footstep sound folder not found.'
registry = u.AssetRegistryHelpers.get_asset_registry()
registry.scan_paths_synchronous([folder], force_rescan=True)
assets = registry.get_assets_by_path(folder, recursive=True)
counts = Counter(str(a.asset_class_path.asset_name) for a in assets)
assert counts['SoundWave'] and counts['SoundCue'], 'The sound pack was not indexed.'

# Load one wave and cue from every surface to verify usable audio, not just filenames.
samples = {}
for asset in assets:
    kind = str(asset.asset_class_path.asset_name)
    if kind not in ('SoundWave', 'SoundCue'):
        continue
    surface = str(asset.package_path).split('/')[3]
    samples.setdefault((surface, kind), asset)
checked = []
for (surface, kind), asset in sorted(samples.items()):
    sound = asset.get_asset()
    assert sound and isinstance(sound, u.SoundBase), str(asset.package_name)
    duration = float(sound.get_editor_property('duration'))
    assert duration > 0, 'No audio duration: '+str(asset.package_name)
    checked.append(dict(surface=surface, type=kind, duration=duration))

cue = samples.get(('Grass1', 'SoundCue'))
assert cue
cue_path = str(cue.package_name)+'.'+str(cue.asset_name)
show_browser = globals().get('SOUND_LIBRARY_SHOW_BROWSER', '-run=' not in u.SystemLibrary.get_command_line().lower())
if show_browser:
    u.EditorAssetLibrary.sync_browser_to_objects([cue_path])
(root/'Saved/sound_library_refresh.json').write_text(json.dumps(dict(
    folder=folder, counts=dict(counts), checked=checked, selected=cue_path,
    map_changed=False, audio_changed=False), indent=2))
u.log('SOUND_LIBRARY_READY: '+str(counts['SoundWave'])+' Sound Waves, '+str(counts['SoundCue'])+' Sound Cues. Open Grass1/CUE to select and preview sounds.')
