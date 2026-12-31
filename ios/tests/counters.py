"""Run in the game directory with the baked cache as the first argument."""
from array import array
from collections import Counter
import json
from pathlib import Path
import re
import sys

sys.path.insert(0,str(Path('platform/dramatic_shape').resolve()))
from world import counter_ids, RECORD


def audit(folder):
    ids=dict(re.findall(r'#define (LAYOUT_\w+) (\d+)',Path('include/constants/layouts.h').read_text()))
    layouts=json.loads(Path('data/layouts/layouts.json').read_text())['layouts']
    counts=Counter()
    for layout in layouts:
        n=ids[layout['id']]
        tags=counter_ids(layout)
        cells=array('H',Path(layout['blockdata_filepath']).read_bytes())
        w=layout['width']
        grid=(folder/f'{n}.floor').read_bytes()[8+512*w*layout['height']:]
        for i,cell in enumerate(cells):
            if cell&1023 not in tags or not cell&3072:
                continue
            counts[layout.get('layout_version','emerald')]+=1
            if i>=w and not cells[i-w]&3072:
                assert grid[i-w]==0,(layout['id'],i,'raised staff tile')
                counts['walkable behind']+=1
        if layout['id']=='LAYOUT_POKEMON_CENTER_1F':
            # The reported counter used to intersect the nurse's feet.
            boxes=(folder/f'{n}.vox').read_bytes()[8:]
            section=[(z,b,h) for x,y,z,r,h,b,*_ in RECORD.iter_unpack(boxes)
                     if x<=8*16+8<r and h>0 and z<7*16 and b>5*16]
            assert section and all(z>=6*16 and h<=16 for z,b,h in section),section
    assert counts['walkable behind'] and counts['frlg'] and counts['emerald']
    print(dict(counts))


if __name__=='__main__':
    audit(Path(sys.argv[1]))
