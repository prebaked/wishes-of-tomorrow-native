"""Munen adaptation of Buildings.lua model/emit at 33dea39 (Emerald pixel units)."""
from functools import lru_cache
from pathlib import Path
import struct
import sys

blocks = struct.unpack('<2006H', Path('data/layouts/MunenVillage/map.bin').read_bytes())
vertices = bytearray()
indices = bytearray()
# Coordinates are local to the 160x144 source crop starting at map tile (11,12).
@lru_cache(None)
def uv(x, row):
    x += 176
    row += 192
    tile = (blocks[row//16*59+x//16]&1023)*4 + (row%16//8)*2 + x%16//8
    return ((tile%16*8+x%8+.5)/128, (tile//16*8+row%8+.5)/2048)

def face(points, art, shade):
    start = len(vertices)//24
    u,v = uv(*art)
    for x,y,z in points:
        vertices.extend(struct.pack('<6f', x+176,y,z+192,u,v,shade))
    indices.extend(struct.pack('<6I',*(start+i for i in (0,1,2,0,2,3))))

def roof_height(x):
    run = min(x-43,131-x)
    return 66 + 3*min(8,max(0,run//4))

def front_depth(x,y):
    row = 125-y
    if 80<=x<96 and 100<=row<124:
        return 119
    if any(left<=x<left+12 for left in (58,82,106)) and (75<=row<88 or 106<=row<119):
        return 124
    if 94<=row<99:
        return 129
    return 126

# Each occupied column is a masonry prism capped by a pitched snow slab.
# Shared interfaces are suppressed; recesses expose real jambs and soffits.
def solid(x,y,z):
    if not 43<=x<132 or y<0:
        return False
    top = roof_height(x)
    if 72<=z<133 and top-5<=y<top:
        return True
    return 46<=x<129 and 78<=z<front_depth(x,y) and y<top-5

directions = [
 ((0,1,0), ((0,1,0),(1,1,0),(1,1,1),(0,1,1))),
 ((0,-1,0), ((0,0,0),(1,0,0),(1,0,1),(0,0,1))),
 ((0,0,1), ((0,0,1),(1,0,1),(1,1,1),(0,1,1))),
 ((0,0,-1), ((0,0,0),(1,0,0),(1,1,0),(0,1,0))),
 ((1,0,0), ((1,0,0),(1,1,0),(1,1,1),(1,0,1))),
 ((-1,0,0), ((0,0,0),(0,1,0),(0,1,1),(0,0,1)))]

def material(x,y,z,n):
    sx=min(127,max(48,x))
    if y>=roof_height(x)-5:
        if n==(0,1,0):
            row=24+(z-72)*36//61
            return (sx,row), (1.05 if x<75 else .85 if x>100 else 1)
        if n[0] and 43<x<131 and z not in (72,132):
            # The vertical risers within the pitched snow are snow as well.
            return (sx,26+(z-72)*30//61), (.91 if n[0]<0 else .76)
        return (sx,62+(roof_height(x)-1-y)%5), (.62 if n[1]<0 else .78)
    row=125-y
    if n==(0,0,1) and z>=118 and row>=67:
        return (sx,row), (.73 if z<120 else .9 if z<124 else 1)
    # Continue a window-free stone course across side walls and gable ends.
    return (50+(z+x)%5,68+(row-68)%24), (.64 if n[1]<0 else .80 if n[0] else .89)

for x in range(43,132):
    for y in range(roof_height(x)):
        for z in range(72,133):
            if not solid(x,y,z): continue
            for n,corners in directions:
                dx,dy,dz=n
                if solid(x+dx,y+dy,z+dz): continue
                art,shade=material(x,y,z,n)
                face([(x+a,y+b,z+c) for a,b,c in corners],art,shade)
Path(sys.argv[1]).write_bytes(struct.pack('<II',len(vertices)//24,len(indices)//4)+vertices+indices)
