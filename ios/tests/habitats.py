"""Validate the terrain and species inputs to the runtime scheduler."""
from pathlib import Path
import json
import re
import struct
import sys


def check(root):
    ids = dict(re.findall(r'^#define (LAYOUT_\w+) (\d+)$',
                          (root / 'include/constants/layouts.h').read_text(), re.M))
    maps = root / 'data/maps'
    groups = json.loads((maps / 'map_groups.json').read_text())
    compiled = (maps / 'groups.inc').read_text().split('gMapGroups::')[-1]
    entries = [name for group in groups['group_order'] if f'.4byte {group}\n' in compiled
               for name in groups[group]]
    layouts = {json.loads((maps / name / 'map.json').read_text())['layout'] for name in entries}
    sizes = {item['id']: (16*item['width'], 16*item['height'])
             for item in json.loads((root / 'data/layouts/layouts.json').read_text())['layouts']}
    assets = root / 'build/native64/DramaticShape'
    assert entries and layouts
    for layout in sorted(layouts):
        mesh = ids[layout]
        floor = assets / f'{mesh}.floor'
        with floor.open('rb') as f:
            w, h = struct.unpack('<II', f.read(8))
        assert (w, h) == sizes[layout] and w % 16 == h % 16 == 0, layout
        assert floor.stat().st_size >= 8 + w*h*2, layout
        voxels = assets / f'{mesh}.vox'
        with voxels.open('rb') as f:
            magic, count = struct.unpack('<4sI', f.read(8))
        assert magic == b'WVO1' and voxels.stat().st_size == 8 + 18*count, layout

    # The renderer and habitat weights must agree on the set of allowed species.
    renderer = (root / 'platform/ambient_species.h').read_text()
    rules = (root / 'platform/field_habitats.h').read_text()
    species = re.findall(r'\bX\(([A-Z_]+)\)', renderer)
    rows = re.findall(r'^    PREF\(([A-Z_]+),', rules, re.M)
    assert species and sorted(species) == sorted(rows) and len(set(rows)) == len(rows) <= 64
    assert not re.search(r'^    (REST|TRIP|DAY|NIGHT)\(', rules, re.M)
    print(len(entries), 'maps,', len(layouts), 'layouts,', len(species), 'species')


if __name__ == '__main__':
    check(Path(sys.argv[1]))
