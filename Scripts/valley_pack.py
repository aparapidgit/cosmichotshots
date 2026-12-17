from pathlib import Path
import zipfile,hashlib,re
p=Path(__file__).resolve().parents[1]
files=['Content/Maps/Track_L01.umap','Scripts/level_tracks/track_01.py','Scripts/level_tracks/data/01_main.csv','Scripts/level_tracks/data/01_shortcut.csv']
for mask in ['Content/FrydisValley/*.uasset','Content/VFX/Surfaces/*ValleyV5.uasset','Scripts/valley_*.py','FrydisValley_V5.*']:
 files.extend(i.relative_to(p).as_posix() for i in p.glob(mask))
notes="""Frydis Valley V5 | Maya 2022 and CosmicHotshotsGame UE 5.7
This is a level patch, not a standalone game. Inspect it in a separate copy of the project.
Track_L01 is S1_L1, 3 laps. Do not overwrite concurrent work. Compare the four shared files in BASE_SHA256.txt against the original checkout before merging. Use all the Content files together. No other level or campaign data is included.
Open FrydisValley_V5.ma with vertex colors displayed. Distances are in cm, Y up. The PNG is a projection of the scene geometry, not an engine capture. The two road meshes are Maya guides. In UE the game's spline generator supplies the driving surfaces. V5 keeps invisible game collision boundaries and uses non-colliding scenery. Static water, rotors and foliage, placeholder colors, no final materials or LOD pass.
For clean regeneration in a fresh copy with the original project scripts, run valley_path.py and valley_art.py with Python 3.12, then valley_maya.py with mayapy 2022. It writes the Maya scene and exports its reloaded geometry to Scripts/maya.json. Run valley_build.py followed by valley_import.py via Unreal Editor Python commandlets with GeometryScripting enabled. Only use the import script on a fresh copy without existing /Game/FrydisValley assets as it reuses existing mesh assets. Run valley_check.py to verify level links. Regeneration overwrites L01 in the working copy.
"""
z=p.parent/'FrydisValley_V5.zip'
with zipfile.ZipFile(z,'w',zipfile.ZIP_DEFLATED,compresslevel=4) as out:
 for file in files:out.write(p/file,file)
 out.writestr('README.txt',notes)
 out.writestr('BASE_SHA256.txt',''.join(hashlib.sha256((Path('F:/CosmicHotshotsProj/CosmicHotshotsGame')/file).read_bytes()).hexdigest()+'  '+file+'\n' for file in files[:4]))
 for log,pattern in [('valley_check','FV5 '),('finalrace',' FINISH RaceVehicle_')]:
  rows=[s for s in (p.parent/(log+'.log')).read_text(errors='replace').splitlines() if pattern in s and 'LogInit:' not in s]
  out.writestr(log+'.txt','\n'.join(rows))
with zipfile.ZipFile(z) as archive:
 assert archive.testzip() is None
 print(len(files),z.stat().st_size,archive.read('finalrace.txt').decode())
