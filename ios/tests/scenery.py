"""Check visible heights independently of the collision and support layers."""
from pathlib import Path
from struct import Struct, unpack_from
import sys

BOX = Struct('<hhhhhhHHH')


def check(folder, layout, x, z, rows, ground, minimum):
    data = (folder / f'{layout}.floor').read_bytes()
    atlas = (folder / f'{layout}.atlas').read_bytes()
    solids = (folder / f'{layout}.vox').read_bytes()
    w, h = unpack_from('<II', data)
    heights = data[8+2*w*h:]
    for tile in range(z-rows+1, z+1):
        assert heights[tile*(w//16)+x] == 0, (layout,x,tile)
        for v in range(16):
            for u in range(16):
                q = ground*4 + 2*(v//8) + u//8
                ink = (q//16*8 + v%8)*128 + q%16*8 + u%8
                pixel = (tile*16+v)*w+x*16+u
                assert data[8+2*pixel:10+2*pixel] == atlas[2*ink:2*ink+2], (layout,x,tile)
    visible = set()
    for left, low, back, right, high, front, *_ in BOX.iter_unpack(solids[8:]):
        if x*16 <= left < right <= (x+1)*16 and z*16 < front <= z*16+16:
            visible.update(range(low, high))
    assert visible and max(visible)+1 >= minimum, (layout,x,z,visible)
    print(layout, x, z, rows, 'bands, height', max(visible)+1)


if __name__ == '__main__':
    folder = Path(sys.argv[1])
    check(folder,789,9,11,1,0x108,16)   # sign
    check(folder,63,1,2,2,0x208,24)     # bar shelves
    check(folder,789,10,14,3,0x108,40)  # slender pine
    check(folder,791,17,17,4,0,55)      # street lamp
    data = (folder/'826.floor').read_bytes()
    w,h = unpack_from('<II',data)
    for row in (30,31):
        assert data[8+2*w*h+row*(w//16)+30] == 16
    print('Shin-Tokyo deck support passed')
