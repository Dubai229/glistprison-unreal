from pathlib import Path
import runpy
folder=Path(__file__).resolve().parent
runpy.run_path(str(folder/'import_first_person_feet.py'))
runpy.run_path(str(folder/'create_prop_gameplay_assets.py'))
