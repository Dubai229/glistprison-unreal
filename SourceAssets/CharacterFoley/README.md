# Character action foley

Final mono PCM WAV sources for `/Game/Prison/Audio/Actions`.

Current gameplay uses Female/Male Effort 1–3: short (about 0.26 s) trimmed variations of the original nonverbal jump effort, with small pitch differences and soft edges. Jump efforts require stamina below 50%; bench efforts are quieter and do not repeat the same variation consecutively. Inhale recordings remain as source assets and are no longer played by the bench.

MetalImpact is a softened and filtered contact from the owner's Metal1 library. UISelect and KeypadTouch are quiet copies of the existing short keypad tap. Door playback uses 1.2x pitch/rate. `Scripts/refine_action_foley.py` prepares the new WAVs; `Scripts/import_refined_action_audio.py` imports only missing clips and leaves open existing assets alone.

- Female/Male Jump, Lift and Inhale: generated original nonverbal vocal effects, trimmed, faded and levelled with `Scripts/process_character_foley.py`. Source takes and their continuation files are retained privately under ignored `Saved/AudioOriginals/CharacterFoley`.
- MetalDoor and MetalGrille: short edited layers from the owner's local TWSFX_FS_Ultimate1 Metal1 landing takes. `Scripts/prepare_metal_door_foley.py` uses exports under `Saved/AudioReview`; the library originals are unchanged.
- Landing effects: three variations each from Sand1, Concrete2, Metal1 and ShallowWater-WetSurface1. These are separate copies in the Actions folder, assigned to SC_Effects.

`Scripts/prepare_action_audio.py` imports the final sources and copies the selected landing waves. It does not save or change any map. All runtime effects follow the existing effects volume setting.
