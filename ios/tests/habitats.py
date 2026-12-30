"""Check scenery against the local assembled layouts and baked voxel geometry."""
from array import array
from functools import lru_cache
from pathlib import Path
import json
import re
import struct
import sys


@lru_cache(maxsize=2)
def terrain(root, layout):
    folder = root / 'build/native64/DramaticShape'
    data = (folder / f'{layout}.floor').read_bytes()
    w, h = struct.unpack_from('<II', data)
    color = array('H', data[8:8+2*w*h])
    voxels = (folder / f'{layout}.vox').read_bytes()
    magic, count = struct.unpack_from('<4sI', voxels)
    assert magic == b'WVO1' and len(voxels) == 8 + 18*count
    top = bytearray(w*h)
    for x, _, z, right, high, front, *_ in struct.iter_unpack('<6h3H', voxels[8:]):
        if high <= 0:
            continue
        for row in range(max(0,z), min(front,h)):
            for col in range(max(0,x), min(right,w)):
                pos = row*w+col
                top[pos] = max(top[pos], high)
    return w, h, color, top


def check(root):
    ids = dict(re.findall(r'^#define (LAYOUT_\w+) (\d+)$',
                          (root / 'include/constants/layouts.h').read_text(), re.M))
    occupied = set()
    for path in (root / 'data/maps').glob('*/map.json'):
        info = json.loads(path.read_text())
        layout = ids.get(info['layout'])
        for event in info.get('warp_events', []) + info.get('object_events', []):
            if event.get('graphics_id') != 'OBJ_EVENT_GFX_LIGHT_SPRITE':
                occupied.add((layout, event['x'], event['y']))

    sites = (root / 'platform/field_habitats.h').read_text()
    rows = re.findall(r'^    (REST|TRIP|DAY|NIGHT)\(([^\n]+)\),$', sites, re.M)
    assert rows
    layouts, species = set(), set()
    for mode, row in sorted(rows, key=lambda entry: entry[1]):
        layout, kind, action, *values = row.split(',')
        layouts.add(layout)
        species.add(kind)
        w, h, color, top = terrain(root, layout)
        for i in ([0] if mode == 'REST' else [0, 3]):
            x, z, height = map(int, values[i:i+3])
            assert 0 <= x < w and 0 <= z < h, row
            pos = z*w+x
            if action == 'DRIFT':
                continue
            assert (layout, x//16, z//16) not in occupied, row
            if action == 'SWIM':
                assert height == -3 and color[pos] & 0x8000, row
            else:
                assert height == top[pos], (row, top[pos])
    print(len(rows), 'sites,', len(layouts), 'distinct meshes,', len(species), 'species')


if __name__ == '__main__':
    check(Path(sys.argv[1]))
