"""Bake the Emerald layouts actually compiled by Wishes, using Dramatic Shape."""
import argparse
import concurrent.futures
import json
import os
from pathlib import Path
import re
import struct
import subprocess
import tempfile

from atlas import make_atlas
from ground import ground_field

here = Path(__file__).resolve().parent
parser = argparse.ArgumentParser()
parser.add_argument("mod", type=Path, nargs="?")
parser.add_argument("--world", action="store_true", help="build atlases for every native layout")
parser.add_argument("--preview", action="store_true", help="only build the three north-up scene atlases")
parser.add_argument("output", type=Path)
parser.add_argument("--jobs", type=int, default=3)
args = parser.parse_args()
if not args.preview and not args.world and not args.mod:
    parser.error("full mesh generation requires a mod directory")
args.output.mkdir(parents=True, exist_ok=True)
layouts = json.loads(Path("data/layouts/layouts.json").read_text())["layouts"]
ids = dict(re.findall(r"#define (LAYOUT_\w+) (\d+)", Path("include/constants/layouts.h").read_text()))
attrs = dict(re.findall(r'const u16 (\w+)\[\] = INCBIN_U16\("([^"]*metatile_attributes.bin)"\)',
                        Path("src/data/tilesets/metatiles.h").read_text()))
banks = {name: Path(attrs[attr]).parent for name, attr in re.findall(
    r'const struct Tileset (\w+)\s*=\s*\{[^}]*?\.metatileAttributes = (\w+)',
    Path("src/data/tilesets/headers.h").read_text()) if attr in attrs}
gfx = Path("src/data/tilesets/graphics.h").read_text()
header = Path("src/data/tilesets/headers.h").read_text()
tile_dirs = {sym:Path(path).parent for sym,path in re.findall(
    r'const u(?:32|8) (\w+)\[\] = INC(?:GFX|BIN)_U(?:32|8)\("([^"]+)"', gfx)}
gfx_dirs = {name:tile_dirs[tiles] for name,tiles in re.findall(
    r'const struct Tileset (\w+)\s*=\s*\{[^}]*?\.tiles = (\w+)',header) if tiles in tile_dirs}
warps = {}
outdoors = {}
for path in Path("data/maps").glob("*/map.json"):
    m = json.loads(path.read_text())
    warps.setdefault(m["layout"],set()).update((w["x"],w["y"]) for w in m.get("warp_events",[]))
    outdoors[m["layout"]] = outdoors.get(m["layout"], False) or m["map_type"] in {
        "MAP_TYPE_TOWN", "MAP_TYPE_CITY", "MAP_TYPE_ROUTE", "MAP_TYPE_OCEAN_ROUTE"}
layouts = [m for m in layouts if m and m["id"] in ids] if args.world else [m for m in layouts if m and m.get("layout_version", "emerald") == "emerald"
           and Path(m["border_filepath"]).exists() and m["id"] in outdoors]
if args.preview:
    layouts = [m for m in layouts if ids[m["id"]] in {"54", "786", "789"}]
    if len(layouts) != 3:
        raise SystemExit("Expected three preview layouts")
pairs = {}
for m in layouts:
    p, s = m["primary_tileset"], m["secondary_tileset"]
    frlg = m.get("layout_version") == "frlg"
    if (p,s,frlg) not in pairs:
        # With no secondary bank installed, all valid metatiles belong to the primary bank.
        sb = banks.get(s,banks[p])
        a = args.output / (f"{p}-{s}" + ("-frlg" if frlg else "") + ".atlas")
        if not a.exists():
            a.write_bytes(make_atlas(banks[p],sb,640 if frlg else 512,7 if frlg else 6,graphics=(gfx_dirs.get(p,banks[p]),gfx_dirs.get(s,sb))))
        pairs[p,s,frlg] = a

def build(m):
    num = ids[m["id"]]
    prefix = args.output / num
    p,s = m["primary_tileset"], m["secondary_tileset"]
    atlas = prefix.with_suffix(".atlas")
    pair = pairs[p,s,m.get("layout_version") == "frlg"]
    if atlas.exists() and not atlas.samefile(pair):
        atlas.unlink()
    if not atlas.exists():
        os.link(pair,atlas)
    if args.preview or args.world:
        return
    mesh,ground = prefix.with_suffix(".mesh"),prefix.with_suffix(".ground")
    if mesh.exists() and ground.exists():
        return
    with tempfile.TemporaryDirectory(dir=args.output) as td:
        temp = Path(td)
        subprocess.run(["luajit",str(here/"map_profile.lua"),str(args.mod),
                        m["blockdata_filepath"],str(m["width"]),str(m["height"]),
                        str(banks[p]/"metatile_attributes.bin"),
                        str(banks.get(s,banks[p])/"metatile_attributes.bin"),
                        str(temp/"classes"),s.removeprefix("gTileset_"),str(temp/"mesh"),
                        str(int(outdoors[m["id"]])),";".join(f"{x},{y}" for x,y in sorted(warps[m["id"]]))], check=True)
        h = [int(row.split()[1]) for row in (temp/"classes").read_text().splitlines()]
        (temp/"ground").write_bytes(ground_field((temp/"mesh").read_bytes(),m["width"],m["height"],h))
        (temp/"mesh").replace(mesh)
        (temp/"ground").replace(ground)
with concurrent.futures.ThreadPoolExecutor(args.jobs) as pool:
    for i,_ in enumerate(pool.map(build,layouts)):
        if i%50==0: print(i+1,"/",len(layouts),flush=True)
print("Baked",len(layouts),"layouts across",len(pairs),"tileset pairs")
