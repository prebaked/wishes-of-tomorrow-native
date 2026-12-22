"""Continuous ground textures for the pitched Munen camera, with prop footprints cleared."""
from array import array
from pathlib import Path
import struct
import sys
from scene_voxels import LAYOUTS,MapModel,RECORD

def write_floor(dest,number,name,width):
    model=MapModel(number,name,width)
    w,h=width*16,model.height*16
    pixels=array('H',(model.pixel(x,z) for z in range(h) for x in range(w)))
    if number==786:
        for i,colour in enumerate(pixels):
            z,x=divmod(i,w)
            if colour==0x7aee and 0x390<=model.tile(x//16,z//16)<=0x39f:
                pixels[i]|=0x8000
    boxes=(dest/f'{number}.vox').read_bytes()
    magic,count=struct.unpack_from('<4sI',boxes)
    if magic!=b'WVO1' or len(boxes)!=8+count*RECORD.size:
        raise ValueError(f'Invalid geometry for {name}')
    for x0,y0,z0,x1,y1,z1,top,_,_ in RECORD.iter_unpack(boxes[8:]):
        if y1>0 or y0>=0:continue
        x0,x1=max(x0,0),min(x1,w)
        if x0>=x1:continue
        run=array('H',[top])*(x1-x0)
        for z in range(max(0,z0),min(h,z1)):
            pixels[z*w+x0:z*w+x1]=run
    with (dest/f'{number}.floor').open('wb') as f:
        f.write(struct.pack('<II',w,h))
        pixels.tofile(f)
if __name__=='__main__':
    for layout in LAYOUTS:write_floor(Path(sys.argv[1]),*layout)
