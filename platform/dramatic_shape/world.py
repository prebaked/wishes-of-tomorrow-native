"""Bake the field layouts using the same tile indices as the engine."""
from array import array
from collections import Counter
from functools import lru_cache
from pathlib import Path
import json
import re
import struct
import sys

from scene_voxels import MapModel, RECORD, HOUSES, ROCK, SNOW, lit
from munen_street import street_furniture

TEXTURE = 0xffff  # Surface sample in the diorama pass, never a palette entry
SNOW_TREE = {0x321,0x323,0x358,0x2ab,0x2a9,0x2b1,0x2b3,0x32b,0x333,0x325,0x2b9,0x2bb,0x363}
SLENDER = {0x2cf,0x2d7,0x2df,0x320,0x35c}
SHRUB = {0xd4,0x33a,0x352,0x353}
RIDGE = ROCK | SNOW | {0x2fd,0x2fe,0x2c2}
GRASS = {0x2c2,0x35f}


attrs = dict(re.findall(r'const u16 (\w+)\[\] = INCBIN_U16\("([^"]*metatile_attributes.bin)"\)',
                        Path("src/data/tilesets/metatiles.h").read_text()))
banks = {name: Path(attrs[attr]).parent for name, attr in re.findall(
    r'const struct Tileset (\w+)\s*=\s*\{[^}]*?\.metatileAttributes = (\w+)',
    Path("src/data/tilesets/headers.h").read_text()) if attr in attrs}

# Use the same metatile behavior bytes as fieldmap.c. Some grass tiles
# share the sheet with canopy art and must take precedence over tree IDs.
behaviors=re.findall(r'^\s*(MB_\w+),',Path('include/constants/metatile_behaviors.h').read_text(),re.M)
grass_ids={i for i,name in enumerate(behaviors) if 'GRASS' in name}

@lru_cache(None)
def grass_bank(name,frlg):
    if name not in banks:
        return set()
    data=(banks[name]/'metatile_attributes.bin').read_bytes()
    size=4 if frlg else 2
    records=array('I' if frlg else 'H',data[:len(data)//size*size])
    return {i for i,v in enumerate(records)
            if ((v&511)==2 if frlg else (v&255) in grass_ids)}

def grasses(layout):
    frlg=layout.get('layout_version')=='frlg'
    split=640 if frlg else 512
    primary=grass_bank(layout['primary_tileset'],frlg)
    secondary=grass_bank(layout['secondary_tileset'],frlg)
    return {t for t in primary if t<split}|{split+t for t in secondary}


def grass_tiles(layout):
    tiles=grasses(layout)
    if layout['secondary_tileset']=='gTileset_SnowStone':
        tiles |= GRASS
    if layout['secondary_tileset']=='gTileset_AshlandTrees':
        tiles.add(0x246)
    return tiles


class World(MapModel):
    def __init__(self, dest, n, layout):
        self.width, self.height = layout['width'], layout['height']
        self.border = Path(layout['border_filepath'])
        self.border_width = layout.get('border_width',2) or 2
        self.cells = array('H', Path(layout['blockdata_filepath']).read_bytes())[:self.width*self.height]
        if len(self.cells) != self.width*self.height:
            raise ValueError(layout['id'])
        self.atlas = array('H', (dest/f'{n}.atlas').read_bytes())
        self.data = bytearray()
        self.groups = Counter()
        self.group = 'terrain'
        self.ground = bytearray(len(self.cells))
        self.replace = {}
        self.grass=grass_tiles(layout)
        self.bank = layout['secondary_tileset'][9:]
        self.primary = layout['primary_tileset'][9:]
        self.snow = layout['secondary_tileset'] == 'gTileset_SnowStone'
        self.general = layout['primary_tileset'] in ('gTileset_General','gTileset_General_Frlg')
        self.frlg = layout.get('layout_version') == 'frlg'
        self.outside = self.general or self.snow or layout['id'] in outdoors
        self.warps = doors.get(layout['id'],set())

    def raise_tile(self,x,z,height,face):
        if not height:
            return
        self.ground[z*self.width+x] = height
        self.box(x*16,0,z*16,x*16+16,height,z*16+16,TEXTURE,face,lit(face,78))

    def tuft(self,x,z,h,blue):
        # The root and the textured ground share the same top plane.
        for i in range(9):
            u=x*16+2+5*(i%3)
            v=z*16+3+5*(i//3)
            high=h+2+(u+3*v)%4
            c=0x662e if blue else self.ink(self.tile(x,z),u,v)
            if self.bank=='AshlandTrees':
                c=0x4210
            self.box(u,h,v,u+2,high,v+2,c,lit(c,83),lit(c,74))
            self.box(u+1,high-1,v,u+3,high+1,v+1,0x7f95 if blue else lit(c,120))

    def sapling(self,x,z,h,radius,snow):
        bark=0x35ce if snow else 0x19b0
        size=radius*3
        ash=self.bank=='AshlandTrees'
        blossom=self.bank in ('SakuraPressGarden','Dojo')
        self.box(x-2,h,z-2,x+2,h+size,z+2,bark)
        for i in range(5):
            r=max(2,radius-abs(i-1)*radius//4)
            y=h+radius+(i*radius)//2
            for j in range(-r,r,2):
                w=max(1,round((r*r-(j+1)**2)**0.5))
                c=(0x7bbd if i>=2 else 0x7799 if i else 0x62ee) if snow else (0x1b0c if i>=3 else 0x1267 if i else 0x15c5)
                if ash: c=(0x35ae,0x39ee,0x4210,0x4a52,0x5275)[i]
                if blossom: c=(0x4511,0x59d8,0x623c,0x6ebf,0x777f)[i]
                self.box(x-w,y,z+j,x+w,y+radius//2+1,z+j+2,lit(c,93+(j+2*i)%10))

    def snowfield(self):
        # Resolve whole tree footprints, including shared crown/base tiles in rows.
        trees=set()
        for z in range(self.height):
            for x in range(self.width):
                t=self.tile(x,z)
                if t in (0x321,0x323,0x358,0x2ab,0x2a9):
                    trees.add((x,z))
                elif t in (0x2b1,0x2b3,0x32b) and (x,z-1) not in trees:
                    trees.add((x,z-1))
                elif t in (0x333,0x325,0x2b9,0x2bb,0x363) and (x,z-2) not in trees:
                    trees.add((x,z-2))
        for z in range(self.height):
            for x in range(self.width):
                t=self.tile(x,z)
                h=0
                if t in RIDGE:
                    h=18 if t in SNOW or t==0x2c2 else 12
                elif t in SHRUB|SLENDER and any(self.tile(x+dx,z+dz) in RIDGE for dx,dz in ((0,1),(0,-1),(1,0),(-1,0))):
                    h=18
                self.raise_tile(x,z,h,0x4ab5)
                if t in self.grass:
                    self.tuft(x,z,h,True)
                if t in SLENDER or t in SHRUB:
                    self.replace[x,z]=0x108
                    if t in (0x2df,0x35c) or t in SHRUB:
                        self.sapling(16*x+8,16*z+10,h,9 if t in SLENDER else 5,True)
                if t in SNOW_TREE or (t-1 in SNOW_TREE and self.tile(x-1,z)==t-1):
                    self.replace[x,z]=0x108
        for x,z in sorted(trees):
            self.tree(x,z)

    def terrain(self):
        tree_tiles=({0x12,0x13,0x14,0x15,0x16,0x17,0x1a,0x1b,0x1c,0x1d,0x1e,0x1f,
                     0x0a,0x0b,0x0c,0x0d,0x0e,0x0f,0x22,0x23,0x24,0x25,0x26,0x27}
                    if self.frlg else
                    {0x0d,0x0e,0x0f,0x15,0x16,0x17,0x1d,0x1e,0x1f,0x25,0x26,0x27,0x2d,0x2e,0x2f,
                     0x35,0x36,0x37,0x40,0x1c6,0x1c7,0x1d4,0x1d5,0x1d6,0x1d7,0x1e4,0x1e5,0x1e6,0x1e7})
        # Alternate vegetation sheets use different IDs even for the same shape.
        # Each entry supplies the painted footprint, root cells, substrate and radius.
        canopy,roots,base,radius=set(),set(),1,11
        if self.bank=='Dojo':
            canopy={0x205,0x206,0x207,0x20d,0x20e,0x20f,0x215,0x216,0x217,
                    0x21d,0x21e,0x21f,0x225,0x226,0x227,0x22d,0x22e,0x22f,
                    0x2db,0x2dc,0x2dd}
            roots={0x216,0x22e}
            base,radius=0x200,14
        elif self.bank=='AshlandTrees':
            canopy={x+i for x in (0x200,0x208,0x210,0x218,0x220,0x228,0x230,0x238,0x240,0x248) for i in range(3)}
            roots={0x221,0x229,0x231,0x249}
            canopy.update((0x276,0x277,0x2a5,0x2a6,0x27e,0x27f))
            roots.update((0x27e,0x27f))
            base,radius=0x237,18
        elif self.primary=='SnowVillageHomes':
            canopy={0x129,0x138,0x139,0x13a,0x13b,0x140,0x141,0x143,0x144,0x148,0x149,0x14b,0x14c,0x150,0x153,0x154,0x15b}
            roots={0x139,0x14b,0x150}
            base,radius=0,14
        elif self.primary=='Route224Primary':
            canopy={*range(2,16),*range(0x11,0x19),0x1b,0x1c,0x1d,0x1e,0x30,0x31,0x32,0x33,0x34,0x3a,0x3b,0x3c,0x3d,0x3e,0x43,0x44,0x47,0x48,0x49,0x4a,0x4b,0x4e,0x4f,0x50,0x51,0x53,0x54,0x55,0x56,0x57,0x58,0x59,0x5a,0x5c,0x5d,0x5e,0x60,0x61,0x62,0x63,0x64,0x65,0x66,0x68,0x69,0x6a,0x6b,0x6c,0x6e,0x6f,0x70,0x71,0x72,0x73,0x74,0x76,0x77,0x78,0x79,0x80,0x83,0x84,0x86,0x8a,0x90,0x91,0x92}
            roots=canopy
            base=0x200
        elif self.bank=='SakuraPressGarden':
            canopy={0x200,0x201,0x202,0x208,0x209,0x20a,0x210,0x211,0x212,0x218,0x219,0x21a,0x220,0x221,0x222,0x228,0x229,0x22a,0x230,0x231,0x232,0x238,0x239,0x23a}
            roots={0x221,0x229,0x239}
            radius=16
        for i,cell in enumerate(self.cells):
            z,x=divmod(i,self.width)
            t=cell&1023
            collision=(cell>>10)&3
            level=cell>>12
            elevated=self.outside and 5<=level<=13 and level%2
            h=(level-3)*3 if elevated else 0
            if t in self.grass:
                self.raise_tile(x,z,h,lit(self.ink(t,8,13),81))
                self.tuft(x,z,h,False)
                continue
            if t in canopy and (x,z) not in self.warps:
                self.replace[x,z]=base
                self.raise_tile(x,z,h,0x39ce)
                if self.bank=='Dojo' and t in roots:
                    for dx,dz,r in ((0,0,10),(-10,1,8),(9,-2,8)):
                        self.sapling(x*16+8+dx,z*16+8+dz,h,r,False)
                elif t in (0x27e,0x27f):
                    self.sapling(x*16+8,z*16+8,h,11,False)
                elif t in roots and (collision or self.tile(x,z+1) not in canopy):
                    self.sapling(x*16+8,z*16+7,h,radius,False)
                continue
            if self.general and t in tree_tiles and self.outside and (x,z) not in self.warps:
                self.replace[x,z]=1
                self.raise_tile(x,z,h,0x2689)
                if collision or self.tile(x,z+1) not in tree_tiles:
                    self.sapling(x*16+8,z*16+9,h,10,False)
                continue
            # A collision flag is independent of elevation. Avoid sealing
            # entrances, water or the map's explicit void material.
            if collision and t and level!=1 and (x,z) not in self.warps:
                cliff=self.general and 0x60<=t<0xb0
                above=self.tile(x,z-1)
                high=14 if cliff else (12 if self.outside else 8)
                if above==t and self.tile(x,z+1)==t:
                    high+=2
                h+=high
            face=lit(self.ink(t,8,13),81)
            self.raise_tile(x,z,h,face)

    def write(self,dest,n):
        if self.snow:
            self.snowfield()
            if n in (786,814):
                for house in HOUSES:
                    self.building(*house)
                street_furniture(self)
        elif n==54:
            self.interior()
        else:
            self.terrain()
        w,h=self.width*16,self.height*16
        # Cache complete scan lines by metatile, not by map pixel.
        @lru_cache(None)
        def strip(t,y):
            row=array('H',(self.ink(t,x,y) for x in range(16)))
            # These snowbank overlays leave transparent gaps where the native
            # background supplies the snow underneath. Keep true black outlines.
            if self.snow and t in (0x350,0x351,0x34a,0x342,0x2c5):
                for x,c in enumerate(row):
                    if not c:
                        row[x]=self.ink(0x2f9,x,y) or 0x77de
            if self.snow and 0x390<=t<=0x39f:
                for x,c in enumerate(row):
                    if c==0x7aee: row[x]|=0x8000
            return row.tobytes()
        pixels=array('H',b''.join(strip(self.replace.get((x,z),self.tile(x,z)),y)
                    for z in range(self.height) for y in range(16) for x in range(self.width)))
        if self.outside and self.border.exists():
            cells=array('H',self.border.read_bytes())
            bw=self.border_width
            bh=len(cells)//bw
            if 0<bw<=16 and 0<bh<=16:
                border=b''.join(strip(cells[z*bw+x]&1023,y)
                                for z in range(bh) for y in range(16) for x in range(bw))
                (dest/f'{n}.border').write_bytes(struct.pack('<II',bw*16,bh*16)+border)
        strip.cache_clear()
        solid=bytearray()
        for box in RECORD.iter_unpack(self.data):
            x,y,z,r,top,b,c,_,_=box
            if top>0:
                solid+=RECORD.pack(*box)
            elif y<0 and min(r,w)>max(0,x):
                start,end=max(0,x),min(r,w)
                row=array('H',[c])*(end-start)
                for v in range(max(0,z),min(b,h)):
                    pixels[v*w+start:v*w+end]=row
        # Flat arenas and generated rooms still have a supported textured slab.
        if not solid:
            solid+=RECORD.pack(0,-2,0,w,0,h,TEXTURE,0x294a,0x2108)
        (dest/f'{n}.vox').write_bytes(struct.pack('<4sI',b'WVO1',len(solid)//RECORD.size)+solid)
        (dest/f'{n}.floor').write_bytes(struct.pack('<II',w,h)+pixels.tobytes()+self.ground)
        return len(solid)//RECORD.size


if __name__=='__main__':
    dest=Path(sys.argv[1])
    doors={}
    outdoors=set()
    for p in Path('data/maps').glob('*/map.json'):
        m=json.loads(p.read_text())
        doors.setdefault(m['layout'],set()).update((v['x'],v['y']) for v in m.get('warp_events',[]))
        if m['map_type'] in ('MAP_TYPE_TOWN','MAP_TYPE_CITY','MAP_TYPE_ROUTE','MAP_TYPE_OCEAN_ROUTE'):
            outdoors.add(m['layout'])
    ids=dict(re.findall(r'#define (LAYOUT_\w+) (\d+)',Path('include/constants/layouts.h').read_text()))
    for layout in json.loads(Path('data/layouts/layouts.json').read_text())['layouts']:
        n=int(ids[layout['id']])
        if len(sys.argv)>2 and str(n) not in sys.argv[2:]: continue
        model=World(dest,n,layout)
        print(n,layout['id'],model.write(dest,n),flush=True)
