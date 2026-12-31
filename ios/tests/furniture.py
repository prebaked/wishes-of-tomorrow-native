"""Inspect baked geometry separately from gameplay collision."""
from pathlib import Path
from struct import Struct, unpack_from
import sys

folder = Path(sys.argv[1])
record = Struct('<hhhhhhHHH')


def model(number):
    vox = (folder / f'{number}.vox').read_bytes()
    floor = (folder / f'{number}.floor').read_bytes()
    w, h = unpack_from('<II', floor)
    grid = floor[8+2*w*h:]
    boxes = list(record.iter_unpack(vox[8:]))
    return boxes, lambda x,z: grid[z*(w//16)+x]


# Layered settings and a baked-in cup must share a single plane
# across both horizontal and vertical tile seams.
for number,x,z,width,height in [(59,2,4,2,12),(60,4,5,4,11),(844,4,5,4,11)]:
    boxes, support = model(number)
    surface = {(l,b) for l,y,b,r,h,f,*_ in boxes
               if h==height and r==l+1 and f==b+1}
    for u in range(x*16+5,(x+width)*16-5):
        assert all((u,v) in surface for v in range(z*16+14,z*16+19)), (number,u)
    assert all(support(i,j)==0 for i in range(x,x+width) for j in (z,z+1))
    assert not any(l<=16*x+16<r and b<=16*z+29<f and y==0
                   for l,y,b,r,h,f,*_ in boxes)

boxes, support = model(63)
# The stack has an elevated crown, two ends and uncovered corners.
for u in (88,103):
    heights = {j for l,y,b,r,h,f,*_ in boxes if l<=u<r and f==45 for j in range(y,h)}
    assert set(range(6,17))<=heights
assert max(h for l,y,b,r,h,f,*_ in boxes if l<=96<r and f==45)>=34
assert not any(l<=80<r and f==45 for l,y,b,r,h,f,*_ in boxes)
assert support(8,3)==support(9,3)==8
assert support(7,3)==0
print('Continuous tops, clearance, cask outlines and seat heights passed')
