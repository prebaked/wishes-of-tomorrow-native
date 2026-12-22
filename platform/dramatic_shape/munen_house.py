"""Build the Munen entrance house in screen-aligned Emerald map coordinates."""
import struct
import sys
from pathlib import Path

# Coordinates in the actual 59-column map. Boundaries follow roof and masonry
# courses. A wall descends one unit per texture pixel, keeping its Z constant.
origin_x, origin_y = 11 * 16, 12 * 16
blocks = struct.unpack("<2006H", Path("data/layouts/MunenVillage/map.bin").read_bytes())
vertices, indices = [], []

def height(y):
    courses = [(16, 59), (24, 63), (30, 64), (61, 60), (66, 59),
               (67, 57), (94, 30), (96, 30), (99, 27), (126, 0)]
    for (y0, h0), (y1, h1) in zip(courses, courses[1:]):
        if y <= y1:
            return h0 + (h1-h0)*(y-y0)/(y1-y0)
    return 0

def roof_facet(x, y):
    # Four pitches meet at a short east-west ridge. Each step is one
    # source pixel high so the snow silhouette retains its pixel scale.
    slopes = (x-46, 129-x, (y-16)*1.5, (62-y)*.8)
    face = min(range(4), key=slopes.__getitem__)
    return max(0, int(slopes[face])//3), (1.07,.86,1.04,.98)[face]

def relief(x, y):
    # Forward extrusion in map units. Eaves and window sills cast a
    # one- or two-pixel reveal; the entrance stays on the original warp.
    if 46 <= x < 129 and (62 <= y < 66 or 94 <= y < 97):
        return 3
    if any(a <= x < a+15 for a in (56,80,105)) and y in (89,90,120):
        return 2
    return 0

for y in range(16, 126):
    for x in range(46, 129):
        # Stepped corners follow the silhouette of the snowy roof.
        if y < 24 and (x < 58-(y-16) or x >= 117+(y-16)):
            continue
        # The shrubs and stairs in front of the wall are ground-level artwork.
        if y >= 121 and not (75 <= x < 99):
            continue
        wx, wy = origin_x+x, origin_y+y
        mid = blocks[(wy//16)*59+wx//16] & 1023
        tile = mid*4+(wy%16//8)*2+wx%16//8
        u, v = (tile%16)*8+wx%8, (tile//16)*8+wy%8
        shade = (1.08 if y < 30 else 1.0 if y < 62 else
                 .85 if y < 67 else .93 if y < 94 else
                 .83 if y < 99 else .97)
        if x < 49 or x >= 126:
            shade *= .90
        lip = relief(x, y)
        # Sample the material once per source texel so steep faces keep
        # their authored pixel scale. The lower lip has a dark fascia.
        if y < 61:
            shade = roof_facet(x+.5,y+.5)[1]
        start = len(vertices)
        for dx, dy in ((0,0),(1,0),(1,1),(0,1)):
            h = height(y+dy) + (roof_facet(x+dx,y+dy)[0] if y < 62 else 0)
            # North-up cabinet projection: screenY = groundZ - height.
            vertices.append((wx+dx, h, wy+dy+h+lip, (u+.5)/128, (v+.5)/2048, shade))
        indices.extend(start+i for i in (0,1,2,0,2,3))
        if lip > relief(x,y-1):
            start = len(vertices)
            h = height(y)
            for dx, offset in ((0,0),(1,0),(1,lip),(0,lip)):
                vertices.append((wx+dx,h,wy+h+offset,(u+.5)/128,(v+.5)/2048,1.04))
            indices.extend(start+i for i in (0,1,2,0,2,3))
with open(sys.argv[1], "wb") as out:
    out.write(struct.pack("<II",len(vertices),len(indices)))
    for vertex in vertices:
        out.write(struct.pack("<6f",*vertex))
    out.write(struct.pack(f"<{len(indices)}I",*indices))
