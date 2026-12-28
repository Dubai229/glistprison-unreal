"""Gameplay runs in native actors; no editor-only Python door tick is installed."""

# Bound background preparation and editor redraw after loading the project.
import unreal as u
for command in ('t.MaxFPS 40', 'Editor.AsyncStaticMeshCompilationMaxConcurrency 2', 'Editor.AsyncTextureCompilationMaxConcurrency 2'):
    u.SystemLibrary.execute_console_command(None, command)

# Refresh copied sound packages even when an older editor asset-registry cache exists.
from pathlib import Path
if '-run=' not in u.SystemLibrary.get_command_line().lower() and '-game' not in u.SystemLibrary.get_command_line().lower():
    if (Path(u.Paths.project_content_dir())/'TWSFX_FS_Ultimate1').is_dir():
        u.AssetRegistryHelpers.get_asset_registry().scan_paths_synchronous(['/Game/TWSFX_FS_Ultimate1'], force_rescan=True)
