"""Remove only the book-and-laurel wall decal from the open map; preserve unsaved edits."""
import datetime
import json
import shutil
from pathlib import Path
import unreal as u

root = Path(__file__).resolve().parents[1]
worlds = u.get_editor_subsystem(u.UnrealEditorSubsystem)
assert worlds.get_editor_world().get_path_name().startswith('/Game/Maps/PrisonLayout.'), 'Open PrisonLayout first.'
assert not worlds.get_game_world(), 'Stop Play first.'
editor = u.get_editor_subsystem(u.EditorActorSubsystem)
actors = editor.get_all_level_actors()
candidates = [a for a in actors if isinstance(a, u.DecalActor)
              and a.decal.get_decal_material()
              and a.decal.get_decal_material().get_name() == 'M_Library_Book_Laurel']
named = [a for a in candidates if a.get_actor_label() == 'Library | Book laurel emblem']
targets = named if named else candidates
assert len(targets) <= 1, 'Multiple book emblems found; leave the other decorations untouched.'
removed = []
if targets:
    backup = root/'Saved/Backups'/('remove_library_emblem_'+datetime.datetime.now().strftime('%Y%m%d_%H%M%S_%f'))
    backup.mkdir(parents=True)
    shutil.copy2(root/'Content/Maps/PrisonLayout.umap', backup/'PrisonLayout_Before.umap')
    with u.ScopedEditorTransaction('Remove library book and laurel wall emblem'):
        for actor in targets:
            removed.append(actor.get_name())
            assert editor.destroy_actor(actor), 'Could not remove the emblem.'
after = editor.get_all_level_actors()
assert {a.get_name() for a in after} == {a.get_name() for a in actors} - set(removed)
(root/'Saved/remove_library_emblem_report.json').write_text(json.dumps(dict(removed=removed, map_saved=False), indent=2))
u.log('LIBRARY_EMBLEM_REMOVED: '+str(len(removed))+'. Save the level when ready; Ctrl+Z can undo the removal.')
