"""Bake north-up orthographic color and world-Z for the Munen review route.

Projection is (x,z-height). Each emitted texel retains the Z of its surface for
live actor occlusion. The orthographic camera only translates during gameplay.
"""
from array import array
from functools import lru_cache
from pathlib import Path
import json
import struct
import sys

DATA = Path("build/native64/DramaticShape")
LAYOUTS = json.loads(Path("data/layouts/layouts.json").read_text())["layouts"]
# Measured roof rectangle and facade ground line in map pixels.
MUNEN = [(158,241,96,147,177),(318,401,80,146,177),(398,449,80,129,167),
         (222,305,208,258,322),(462,545,240,291,322),
         (638,705,277,324,357),(702,754,277,324,357),(750,817,277,324,357)]
# Snow conifer bands: top, middle and lower foliage in the SnowStone tile bank.
TREE_BANDS = {v:band for band,values in enumerate(((0x323,0x324,0x321,0x322),
              (0x32b,0x32c,0x31c,0x2b1,0x2b2),(0x333,0x334,0x325,0x2b9,0x2ba)))
              for v in values}

@lru_cache(None)
def light(c, level):
    return sum(min(31,((c>>s)&31)*level//100)<<s for s in (0,5,10))

def bake(id_, layout, dest):
    w,h=layout['width']*16,layout['height']*16
    cells=array('H',Path(layout['blockdata_filepath']).read_bytes())
    atlas=array('H',(DATA/f'{id_}.atlas').read_bytes())
    colors=array('H',[0])*(w*h)
    zbuf=array('h',[-32768])*(w*h)
    tx=array("b",[0])*(w*h); ty=array("b",[0])*(w*h); lighting=bytearray(w*h)
    def source(x,y):
        block=cells[(y//16)*(w//16)+x//16]&1023
        tile=4*block+2*((y&15)//8)+(x&15)//8
        return atlas[(tile//16*8+y%8)*128+tile%16*8+x%8]
    def emit(x,vertical,z,sx,sy,level):
        row=z-vertical
        if 0<=row<h and 0<=x<w:
            i=row*w+x
            if z>=zbuf[i]:
                zbuf[i]=z;colors[i]=light(source(sx,sy),level)
                tx[i]=sx-x;ty[i]=sy-row;lighting[i]=level
    # Flat terrain follows the field map lattice. Build crown, furniture and
    # cliff volumes from their material bands, retaining a filled ground plane.
    stone={0x4ab5,0x3e52,0x5f39,0x4610}
    floor={0x2f19,0x15d2,0x2696,0x1e35,0x624d,0x7af1}
    # A cliff face is a continuous surface. Group contiguous rock pigment
    # vertically so pale snow flecks in the wall travel with the masonry.
    cliffs=array('h',[-1])*(w*h)
    if id_!=54:
        for x in range(w):
            rows=[y for y in range(h) if cells[(y//16)*(w//16)+x//16]&3072
                  and source(x,y) in stone]
            start=0
            while start<len(rows):
                end=start
                while end+1<len(rows) and rows[end+1]-rows[end]<=6: end+=1
                top,bottom=rows[start],rows[end]
                if bottom-top>=3:
                    for y in range(max(0,top-2),bottom+1):
                        cliffs[y*w+x]=bottom
                start=end+1
    water=bytearray(w*h)
    for y in range(h):
        for x in range(w):
            c=source(x,y); i=y*w+x
            word=cells[y//16*(w//16)+x//16]; mid=word&1023
            blocked=bool(word&3072)
            r,g,b=(c&31,(c>>5)&31,c>>10)
            emit(x,0,y,x,y,100)
            if id_!=54 and mid==0x396:
                zbuf[i]=y-2
                water[i]=1
                continue
            band=TREE_BANDS.get(mid)
            if id_!=54 and band is not None and c in (0x7bbd,0x6f35,0x7799,0x72cf,0x5e0f,0x65f5,0x55ec,0x522e,0x418a,0x6251):
                left=mid in (0x323,0x321,0x32b,0x31c,0x2b1,0x333,0x325,0x2b9)
                u=x%16+(0 if left else 16)
                height=max(1,46-band*16-y%16)
                crown=max(0,14-abs(15-u))
                rise=(height*(12+crown//2))//46
                shade=108-u//2
            elif cliffs[i]>=0:
                height=min(18,cliffs[i]-y)
                rise=(height+3)//5
                shade=96 if height<14 else 101
            elif id_==54 and blocked and y>=12 and c not in floor:
                height=10+(15-y%16)//2;rise=4;shade=95
            else:continue
            for lift in range(rise+1):
                emit(x,height+lift,y+height,x,y,shade if lift==rise else shade-3)
    for x0,x1,y0,eave,foot in MUNEN if id_==786 else ():
        # Extrude the masonry to the measured footprint. Window glazing and
        # doorway recesses have a rear plane; the eave and trim project forward.
        for x in range(x0+1,x1-1):
            for row in range(eave,foot):
                # Align glazing with its frame. Pane edges shade the recess;
                # the doorway's sill stays on the original walkable map cell.
                c=source(x,row)
                pane=(c>>10)>(c&31)+3
                shade=85 if pane else 78 if row<eave+5 else 100
                emit(x,foot-row,foot,x,row,shade)
        # Resolve the roof cap and the fascia independently. Low sun from the
        # northwest lights the four pitches consistently across adjoining texels.
        front=foot+3; height=foot-eave+2
        back=front-(eave-y0+1)
        for x in range(x0-2,x1+2):
            sx=max(x0+3,min(x1-4,x))
            for z in range(back,front+1):
                bevel=max(0,8-(z-back))
                if x<x0-2+bevel or x>=x1+2-bevel: continue
                run=min(x-x0+2,x1+1-x,z-back,front-z)
                top=height+max(0,min(12,run//2))
                sy=y0+min(eave-y0-2,max(2,z-back))
                corner=max(0,8-min(sx-x0,x1-1-sx))
                sy=max(y0+corner,sy)
                shade=107 if z-back==run else 88 if x1+1-x==run else 96 if front-z==run else 103
                for yy in range(height-3,top+1):
                    rim=z==front and yy<height
                    emit(x,yy,z,sx,eave-2 if rim else sy,76 if rim else shade)
    # Short directional shadows tie each volume to its ground plane. March
    # toward the light in the projected cache and compare world elevations.
    for y in range(1,h):
        for x in range(1,w):
            i=y*w+x
            height=zbuf[i]-y
            for step in (2,4,7,11):
                if x<step or y<step: break
                j=(y-step)*w+x-step
                if zbuf[j]-(y-step)>height+step*3:
                    amount=83+step
                    lighting[i]=lighting[i]*amount//100
                    colors[i]=light(colors[i],amount)
                    break
            if water[i]: lighting[i]|=128
    with (dest/f'{id_}.scene').open('wb') as f:
        f.write(struct.pack('<II',w,h));colors.tofile(f);zbuf.tofile(f);tx.tofile(f);ty.tofile(f);f.write(lighting)
    print(id_,w,h,flush=True)

for id_,key in ((786,'LAYOUT_MUNEN_VILLAGE'),(54,'LAYOUT_LITTLEROOT_TOWN_BRENDANS_HOUSE_1F'),(789,'LAYOUT_MELTING_MILE')):
    bake(id_, next(l for l in LAYOUTS if l['id']==key),Path(sys.argv[1]))
