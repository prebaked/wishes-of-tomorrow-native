"""Find standing height at the cell centre on the actual emitted mesh."""
import math
import struct


def ground_field(mesh, width, height, fallback):
    n, _ = struct.unpack_from("<II", mesh)
    result = [None] * (width * height)
    for offset in range(8, 8 + n * 24, 96):
        quad = list(struct.iter_unpack("<6f", mesh[offset:offset + 96]))
        for tri in [(0,1,2), (0,2,3)]:
            a,b,c = (quad[i] for i in tri)
            det = (b[2]-c[2])*(a[0]-c[0]) + (c[0]-b[0])*(a[2]-c[2])
            if abs(det) < 0.0001:
                continue
            left = max(0, math.ceil((min(a[0],b[0],c[0])-8)/16))
            right = min(width-1, math.floor((max(a[0],b[0],c[0])-8)/16))
            top = max(0, math.ceil((min(a[2],b[2],c[2])-8)/16))
            bottom = min(height-1, math.floor((max(a[2],b[2],c[2])-8)/16))
            for z in range(top,bottom+1):
                for x in range(left,right+1):
                    dx,dz = x*16+8-c[0],z*16+8-c[2]
                    u = ((b[2]-c[2])*dx+(c[0]-b[0])*dz)/det
                    v = ((c[2]-a[2])*dx+(a[0]-c[0])*dz)/det
                    if min(u,v,1-u-v) < -0.0001:
                        continue
                    h = round(u*a[1]+v*b[1]+(1-u-v)*c[1])
                    i = z*width+x
                    if result[i] is None or result[i]<h:
                        result[i]=h
    heights = [fallback[i] if v is None else v for i,v in enumerate(result)]
    return struct.pack("<II",width,height)+struct.pack("<%dh"%len(heights),*heights)
