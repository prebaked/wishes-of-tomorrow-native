"""Validate baked layout coverage, format and vegetation supports from the game root."""
from array import array
from pathlib import Path
import json
import re
import struct
import sys

from world import grass_tiles, RECORD, TEXTURE


def verify(dest):
    ids=dict(re.findall(r'#define (LAYOUT_\w+) (\d+)',Path('include/constants/layouts.h').read_text()))
    maps=[json.loads(path.read_text()) for path in Path('data/maps').glob('*/map.json')]
    referenced={m['layout'] for m in maps}
    layouts=json.loads(Path('data/layouts/layouts.json').read_text())['layouts']
    if referenced-set(ids):
        raise ValueError(referenced-set(ids))
    # Unselected map groups have null pointers even though their JSON and
    # layout resources exist in a combined source checkout.
    table=Path('data/maps/groups.inc').read_text().split('gMapGroups::')[0]
    compiled=re.findall(r'\.4byte (\w+)',table)
    playable={json.loads((Path('data/maps')/name/'map.json').read_text())['layout']
              for name in compiled if name!='NULL'}
    if not playable or not playable<=referenced:
        raise ValueError('Compiled map table does not match the layout inventory')
    total=raised=patches=0
    for layout in layouts:
        n=ids[layout['id']]
        surface=(dest/f'{n}.floor').read_bytes()
        geometry=(dest/f'{n}.vox').read_bytes()
        w,h=struct.unpack_from('<II',surface)
        if (w,h)!=(layout['width']*16,layout['height']*16) or len(surface)!=8+2*w*h+w*h//256:
            raise ValueError(f'Floor dimensions or support grid mismatch in {n}')
        if layout['id'] in referenced and not any(surface[8:8+2*w*h]):
            raise ValueError(f'Blank surface in {n}')
        magic,count=struct.unpack_from('<4sI',geometry)
        if magic!=b'WVO1' or not 0<count<=2000000 or len(geometry)!=8+count*RECORD.size:
            raise ValueError(f'Invalid box stream in {n}')
        total+=count
        grass=grass_tiles(layout)
        if not grass:
            continue
        cells=array('H',Path(layout['blockdata_filepath']).read_bytes())
        heights=surface[8+w*h*2:]
        shelves=set()
        stems=set()
        for x,y,z,r,top,b,c,_,_ in RECORD.iter_unpack(memoryview(geometry)[8:]):
            if c==TEXTURE and r-x==16 and b-z==16:
                shelves.add((x//16,z//16,top))
            elif r-x==2 and b-z==2 and top>y:
                stems.add((x,z,y))
        for i,level in enumerate(heights):
            tile=cells[i]&1023
            if tile not in grass:
                continue
            z,x=divmod(i,w//16)
            key=(x,z,level)
            patches+=1
            complete=all((16*x+2+5*u,16*z+3+5*v,level) in stems
                         for u in range(3) for v in range(3))
            ridge=layout['secondary_tileset']=='gTileset_SnowStone' and tile==0x2c2
            if not complete or (level and key not in shelves) or (ridge and not level):
                raise ValueError(f'Unsupported grass in {n} at {x},{z} height {level}')
            raised+=bool(level)
    print(f'{len(compiled)} compiled maps, {len(playable)} compiled layouts, '
          f'{len(maps)} source maps, {len(referenced)} referenced layouts, {len(layouts)} caches, '
          f'{total} boxes, {patches} grass cells verified ({raised} raised)')


if __name__=='__main__':
    verify(Path(sys.argv[1]))
