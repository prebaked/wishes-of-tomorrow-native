"""Build solid, north-up Wishes field models from the map's actual pixel art.

WVO1 contains little-endian axis-aligned cuboids in native field pixels.
The three BGR555 face materials are for the top, south wall and side walls.
Based on Dramatic Shape's per-surface sprite reconstruction (Buildings.lua).
"""
from array import array
from collections import Counter
from functools import lru_cache
from math import atan2, cos, hypot, sin, pi, floor
from pathlib import Path
import struct
import sys
from munen_street import street_furniture

LAYOUTS = ((786, "MunenVillage", 59), (54, "LittlerootTown_BrendansHouse_1F", 7),
           (789, "MeltingMile", 39))
# Source rectangle (left, exclusive right, roof back, fascia, ground line).
HOUSES = ((158,241,96,147,177), (318,401,80,146,177), (398,449,80,129,167),
          (222,305,208,258,322), (462,545,240,291,322),
          (638,705,277,324,357), (702,754,277,324,357), (750,817,277,324,357))
TREE_TOPS = {0x323, 0x321, 0x358, 0x2ab}
TREE_MIDDLES = {0x32b, 0x2b1, 0x2b3}
TREE_BOTTOMS = {0x333, 0x2b9, 0x2bb, 0x363, 0x325}
ROCK = {0x2ff,0x2fa,0x2f6,0x309,0x30a,0x2f5,0x2fb,0x2fc,0x2f4,0x2f3}
SNOW = {0x2f8,0x2f9,0x2f2}
RECORD = struct.Struct('<hhhhhhHHH')


@lru_cache(None)
def lit(c, percent):
    return sum(min(31, (c >> shift & 31) * percent // 100) << shift for shift in (0, 5, 10))


class MapModel:
    def __init__(self, number, name, width):
        self.width = width
        self.cells = array('H', Path(f'data/layouts/{name}/map.bin').read_bytes())
        self.height = len(self.cells) // width
        self.atlas = array('H', Path(f'build/native64/DramaticShape/{number}.atlas').read_bytes())
        self.data = bytearray()
        self.groups = Counter()
        self.group = 'terrain'

    def tile(self, x, z):
        if 0 <= x < self.width and 0 <= z < self.height:
            return self.cells[z*self.width+x] & 1023
        return -1

    def ink(self, tile, x, z):
        t = tile*4 + ((z & 15)//8)*2 + (x & 15)//8
        return self.atlas[((t//16)*8+(z&7))*128 + (t%16)*8+(x&7)]

    def pixel(self, x, z):
        return self.ink(self.tile(x//16, z//16), x, z)

    def box(self, x0, y0, z0, x1, y1, z1, top, front=None, side=None):
        if x1<=x0 or z1<=z0 or y1<=y0:
            return
        self.data += RECORD.pack(x0,y0,z0,x1,y1,z1,top,
                                 lit(top,80) if front is None else front,
                                 lit(top,69) if side is None else side)
        self.groups[self.group] += 1

    def ground_patch(self, left, top, right, bottom, tile):
        # Replacement material fills the footprint exposed by camera parallax.
        for z in range(top,bottom,4):
            for x in range(left,right,8):
                c=self.ink(tile,x+2,z+1)
                self.box(x,-2,z,min(x+8,right),0,min(z+4,bottom),c)

    def building(self, left, right, back_art, eave, foot):
        self.group='building'
        self.ground_patch(left-2,back_art-1,right+2,foot,0x108)
        width=right-left
        front=foot-3
        wall_height=foot-eave
        depth=eave-back_art+3
        back=front-depth
        mortar=self.pixel(left+7,eave+4)
        # The wall core leaves space for a 7px door reveal and 3px window reveals.
        self.box(left+3,0,back+3,right-3,wall_height,front-8,mortar,
                 lit(mortar,84),lit(mortar,72))
        # Continue the actual stone course from a window-free vertical strip
        # around the short returns. The extended corners and sill are geometry.
        for side_x in (left+2,right-3):
            for y in range(0,wall_height,2):
                row=foot-1-y
                for z in range(back+3,front,4):
                    sx=left+4+((z-back)//4 + y//4)%4
                    c=self.pixel(sx,row)
                    if (c>>10)>(c&31)+3:
                        c=mortar
                    self.box(side_x,y,z,side_x+1,min(wall_height,y+2),min(front,z+4),
                             lit(c,96),lit(c,87),lit(c,84))
        # Glass and sash occupy the same rear plane. Join adjacent colored
        # sheets across painted mullions before assigning a depth to the frame.
        glass={(u,row) for u in range(left+3,right-3) for row in range(eave,foot)
               if self.pixel(u,row) in (0x7607,0x7ac8)}
        panes=[]
        while glass:
            first=glass.pop()
            group=[first]
            for u,v in group:
                for du,dv in ((1,0),(-1,0),(0,1),(0,-1),(2,0),(-2,0),
                              (0,2),(0,-2),(3,0),(-3,0),(0,3),(0,-3),
                              (4,0),(-4,0),(0,4),(0,-4)):
                    neighbor=u+du,v+dv
                    if neighbor in glass:
                        glass.remove(neighbor)
                        group.append(neighbor)
            xs,ys=zip(*group)
            if len(group)>5:
                panes.append((min(xs)-1,min(ys)-1,max(xs)+2,max(ys)+2))
        for row in range(eave,foot):
            y=foot-1-row
            x=left+3
            while x<right-3:
                def wall_material(u):
                    c=self.pixel(u,row)
                    door=(left==222 and 256<=u<272 and row>=297)
                    pane=any(x0<=u<x1 and y0<=row<y1 for x0,y0,x1,y1 in panes)
                    inset=7 if door else 2 if pane else 0
                    if row in (eave+1,eave+2) or (left==222 and 283<=row<=287):
                        inset=-2
                    return c,inset,door
                c,inset,door=wall_material(x)
                end=x+1
                while end<right-3 and wall_material(end)==(c,inset,door):
                    end+=1
                self.box(x,y,front-9,end,y+1,front-inset,lit(c,106),
                         (32768 if door else 0) | c,lit(c,76))
                x=end
        # Stepped hipped roof, with fascia thickness and separate snow mantle.
        # True roof and eave depth gives the back silhouette room to slide in
        # perspective. All colors are sampled from this building's own roof.
        roofleft,roofright=left-4,right+4
        roofback,rooffront=back-4,front+5
        for z in range(roofback,rooffront,4):
            for x in range(roofleft,roofright,4):
                rx=min(x-roofleft+2,roofright-x-2)
                rz=min(z-roofback+2,rooffront-z-2)
                if rx+rz<6:continue
                slope=max(0,min(rx,rz))
                y=wall_height+2+(slope//6)*5
                sx=max(left+6,min(right-7,x+2))
                sy=back_art+5+(z-roofback)*(eave-back_art-9)//(rooffront-roofback)
                c=self.pixel(sx,sy)
                if c in (0x779b,0x7337):c=self.pixel((left+right)//2,back_art+10)
                # Four lit planes read clearly at native 240x160 size.
                slope_light=106 if rz<rx and z<(roofback+rooffront)//2 else 91 if rz<rx else 105 if x<(left+right)//2 else 84
                c=lit(c,slope_light)
                x1=min(x+4,roofright);z1=min(z+4,rooffront)
                if min(rx,rz)<4:
                    trim=self.pixel(sx,eave-1)
                    self.box(x,wall_height-2,z,x1,wall_height+2,z1,
                             c,lit(trim,70),lit(trim,61))
                self.box(x,wall_height+1,z,x1,y+3,z1,c,lit(c,78),lit(c,69))
        # Main house porch stone steps are outside the door's recess.
        if left==222:
            for n in range(3):
                c=self.pixel(264,foot-1-n)
                self.box(252+n,0,front+n*2,276-n,3-n,front+n*2+2,c)

    def tree(self, cell_x, cell_z):
        self.group='conifer'
        cx, foot=cell_x*16+16,(cell_z+3)*16-3
        # Remove only foliage pixels from the old billboard. Several map
        # variants combine a crown with the pale cliff behind it; replacing
        # the surrounding rectangle erases that cliff and forms a square pad.
        tree_ink={0x7bbd,0x6f35,0x7799,0x72cf,0x5e0f,0x65f5,0x55ec,0x522e,0x418a,0x6251}
        for z in range(max(0,foot-45),min(self.height*16,foot+2)):
            x=max(0,cx-16)
            while x<min(self.width*16,cx+16):
                if self.pixel(x,z) not in tree_ink:
                    x+=1
                    continue
                end=x+1
                while end<min(self.width*16,cx+16) and self.pixel(end,z) in tree_ink:
                    end+=1
                self.box(x,-2,z,end,0,z+1,self.ink(0x108,x,z))
                x=end
        def crown(x0,y0,z0,x1,y1,z1,*materials):
            self.box(x0,round(y0*1.43),z0,x1,round(y1*1.43),z1,*materials)
        bark=self.ink(0x2b9,13,8)
        crown(cx-3,0,foot-4,cx+3,17,foot+2,bark,lit(bark,91),lit(bark,67))
        # Separate boughs radiate from the trunk. Branch tips hang below the
        # inner needles; each off-axis lobe collects its own mantle of snow.
        # Break up the snow with the atlas's exposed blue-green underside.
        phase=(cell_x*13+cell_z*7)%17/17
        for tier,(base,radius) in enumerate(((10,16),(20,13),(30,10),(39,6))):
            arms=7 if tier<2 else 5
            for dz in range(-radius,radius+1,2):
                for dx in range(-radius,radius+1,2):
                    px,pz=dx+1,dz+1
                    angle=atan2(pz,px)
                    distance=hypot(px,pz)
                    branch=(angle/(2*pi)+phase+tier*.19)*arms
                    arm=floor(branch+.5)
                    centered=abs(branch-arm)*2
                    reach=radius*(1-.27*centered)
                    if distance>reach:continue
                    u=distance/reach
                    # Neighboring arms droop by different amounts. The crown
                    # and its pointed tip stay continuous at their shared stem.
                    branch_drop=(arm*3+tier+cell_x)%4
                    y=round(base+10*(1-u)-branch_drop*u)
                    x=cx+dx;z=foot-7+dz
                    snow=0x7bbd if px<1 and pz<6 else 0x7799 if px<5 else 0x6f35
                    needles=lit(0x6f35,78) if tier<2 else 0x72cf
                    exposed=(u>.64 and centered>.60) or (u>.85 and (arm+tier)%3==0)
                    crown(x,y-3,z,x+2,y,z+2,needles,lit(needles,92),lit(needles,84))
                    if not exposed:
                        crust=2 if u>.78 else 3
                        crown(x,y,z,x+2,y+crust,z+2,snow,lit(snow,94),lit(snow,86))
        crown(cx-1,45,foot-8,cx+2,53,foot-5,0x7bbd,0x7799,0x6f35)

    def outdoors(self):
        self.group='cliff'
        # Sample one continuous height field over the union of the cliff tiles.
        # A sedimentary shelf changes elevation over several metatiles, with a
        # long exposed seam where it steps down. Snow lies on that whole shelf.
        cliff_tiles=ROCK|SNOW
        w,h=self.width*4,self.height*4
        heights={}
        for gz in range(h):
            for gx in range(w):
                tile=self.tile(gx//4,gz//4)
                if tile not in cliff_tiles:continue
                x,z=gx*4,gz*4
                edge=any(self.tile((x+dx)//16,(z+dz)//16) not in cliff_tiles
                         for dx,dz in ((8,0),(-8,0),(0,8),(0,-8)))
                pinch=3 if edge else 0
                undulation=sin(x*.036+z*.009)+.71*sin(z*.041-x*.012)
                # Named rock-face bands are at the lower surface; the
                # snowy plateau rises above them on the north and west banks.
                level=17 if tile in SNOW else 10
                heights[gx,gz]=level-pinch+round(undulation*1.25)
        for (gx,gz),height in heights.items():
            x,z=gx*4,gz*4
            c=self.pixel(x+1,z+1)
            # Bind snow into broad wind-carved patches over the upper plane.
            drift=sin(.037*x+.015*z)+.53*cos(z*.055-x*.012)
            snow=0x77de if drift>-.20 else 0x739b if drift>-.94 else 0x5f39
            tile=self.tile(gx//4,gz//4)
            # Preserve the cold granite on banks. Reserve snow caps for
            # white authored surfaces and the occasional crest on dark rock.
            if tile in ROCK and c not in (0x739b,0x77de):
                rocktones={0x3e52:0x4ab5,0x4610:0x4ab5,0x4ab5:0x5f39,0x5f39:0x5f39}
                snow=rocktones.get(c,0x5f39)
            elif tile in SNOW and c==0x5f39:
                snow=0x739b
            exposed=min(heights.get((gx+1,gz),0),heights.get((gx-1,gz),0),
                        heights.get((gx,gz+1),0))<height-3
            if exposed:
                # Solid bedrock courses meet at the same depth. The topmost
                # overhanging lip stays pale; the lower ledge shows its layers.
                seam=min(height-5,max(2,round(4+1.5*sin(x*.045+z*.035))))
                face=0x4ab5 if c in (0x4ab5,0x77de,0x739b) else 0x3e52
                self.box(x,0,z,x+4,seam,z+4,face,lit(face,86),lit(face,77))
                self.box(x,seam,z,x+4,seam+2,z+4,0x3e52,0x3e52,0x4610)
                self.box(x,seam+2,z,x+4,height-2,z+4,face,face,lit(face,86))
                self.box(x,height-2,z,x+4,height,z+4,snow,lit(snow,94),lit(snow,83))
            else:
                self.box(x,0,z,x+4,height,z+4,snow,0x5f39,0x4ab5)
        trees=set()
        for tz in range(self.height):
            for tx in range(self.width):
                tile=self.tile(tx,tz)
                if tile in TREE_TOPS:trees.add((tx,tz))
                if tile in TREE_MIDDLES and self.tile(tx,tz-1) not in TREE_TOPS:
                    trees.add((tx,tz-1))
                if tile in TREE_BOTTOMS and self.tile(tx,tz-1) not in TREE_MIDDLES:
                    trees.add((tx,tz-2))
        for tx,tz in sorted(trees):self.tree(tx,tz)

    def furniture(self,left,back,right,front,height,top_band,floor=0x201):
        self.group='furniture'
        self.ground_patch(left,back,right,front,floor)
        # Decode vertical fascia and horizontal top from their separate bands.
        self.box(left+1,0,front-top_band,right-1,height-2,front-2,
                 self.pixel(left+2,back+2))
        for z in range(0,top_band,2):
            for x in range(left,right,2):
                c=self.pixel(x,min(front-1,back+z))
                self.box(x,height-2,front-top_band+z,min(x+2,right),height,
                         min(front,front-top_band+z+2),c)
        for y in range(height):
            row=front-1-y*(front-back-top_band)//height
            x=left
            while x<right:
                c=self.pixel(x,row)
                end=x+1
                while end<right and self.pixel(end,row)==c:end+=1
                self.box(x,y,front-2,end,y+1,front,lit(c,104),c,lit(c,76))
                x=end

    def dining_table(self):
        self.group='furniture'
        # The table top and table legs are separate surfaces, with the rug
        # visible between the legs. Preserve the actual rug under its feet.
        rug=0x624d
        self.box(16,-2,95,47,0,129,rug)
        for x in (20,40):
            for z in (109,124):
                self.box(x,0,z,x+3,13,z+3,0x2696,0x1e35,0x15d2)
        # Maple apron sits under the pink tabletop. The dark gap between
        # the apron and the floor is open through to the rug.
        self.box(19,9,108,45,12,128,0x2696,0x1e35,0x15d2)
        for z in range(107,130):
            for x in range(18,46):
                row=96+z-107
                c=self.pixel(x,row)
                if c in (0x624d,0x7af1):continue
                self.box(x,12,z,x+1,14,z+1,c,0x55fa,0x4a10)

    def chair(self,left,foot,faces_east):
        self.group='chairs'
        rug=0x624d
        self.box(left-1,-2,foot-17,left+12,0,foot+1,rug)
        for x in (left+1,left+8):
            for z in (foot-8,foot-2):
                self.box(x,0,z,x+2,6,z+2,0x4a10,0x354a,0x354a)
        self.box(left,5,foot-9,left+11,7,foot,0x37f6,0x2711,0x2711)
        side=left if faces_east else left+9
        self.box(side,7,foot-9,side+2,14,foot,0x37f6,0x2711,0x2711)
        self.box(side,13,foot-9,side+2,14,foot,0x7fff,0x37f6,0x2711)

    def interior(self):
        # Back cabinets, sink and stove, island cabinet, dining table and
        # seats. Keep the stairs and warp carpet as live floor features.
        for props in ((0,18,16,47,28,8),(17,27,48,47,15,12),
                      (81,36,97,54,13,9),(97,27,111,50,24,9),
                      (16,65,47,88,14,17)):
            self.furniture(*props)
        self.dining_table()
        for foot in (112,130):
            self.chair(3,foot,True)
            self.chair(50,foot,False)


def main(dest):
    dest.mkdir(parents=True,exist_ok=True)
    for number,name,width in LAYOUTS:
        model=MapModel(number,name,width)
        if number==54:
            model.interior()
        else:
            model.outdoors()
        if number==786:
            for house in HOUSES:model.building(*house)
            street_furniture(model)
        count=len(model.data)//RECORD.size
        (dest/f'{number}.vox').write_bytes(struct.pack('<4sI',b'WVO1',count)+model.data)
        print(name,count,dict(model.groups))


if __name__=='__main__':
    main(Path(sys.argv[1]))
