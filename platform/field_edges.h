#ifndef WISHES_FIELD_EDGES_H
#define WISHES_FIELD_EDGES_H

/* Weight only the portion of a pixel straddling a texel boundary.
 * Keep a flat center to preserve linework and never mix water flags. */
static inline unsigned texel_weight(float f)
{
    float edge=fabsf(f-0.5f)-0.10f;
    return edge>0 ? (unsigned)(edge*40.0f+0.5f) : 0u;
}

static inline uint16_t terrain_mix(uint16_t a,uint16_t b,unsigned weight)
{
    return ((a|b)&0x8000u) || a==b ? a : field_mix(a,b,weight);
}

/* Estimate coverage along the short stair steps of a projected edge.
 * Follow the same pair of surfaces along the tangent. An endpoint
 * contributes only when the silhouette turns towards the current pixel.
 * Long straight edges and thin details keep their original contrast. */
static int edge_end(int x,int y,int dx,int dy,int sign,const uint16_t *src)
{
    int p=y*W+x, across=dy*W+dx;
    float a=solid_depth[p], b=solid_depth[p+across];
    for (int k=1;k<=4;k++) {
        x+=dy*sign;
        y+=dx*sign;
        if (x<1 || x>=W-1 || y<1 || y>=H-1 ||
            wishes_layers[y][x]==254 || wishes_layers[y+dy][x+dx]==254) break;
        int q=y*W+x;
        if (fabsf(solid_depth[q]-solid_depth[q+across])<=5.0f &&
            (!src[q])==(!src[q+across])) {
            if (fabsf(solid_depth[q]-b)<fabsf(solid_depth[q]-a) ||
                ((!src[p])!=(!src[p+across]) && (!src[q])==(!src[p+across])))
                return 10-2*k;
            return -1;
        }
        a=solid_depth[q];
        b=solid_depth[q+across];
    }
    return 0;
}

/* Estimate diagonal coverage only where two geometry silhouettes meet.
 * Never classify texture contrast alone as an edge. The sole exception
 * is the black void framing interior floors, which has no depth break.
 * Read all neighbors from the same unfiltered image. */
static void smooth_silhouettes(uint16_t *pixels, int interior)
{
    static uint16_t source[W*H];
    memcpy(source,pixels,sizeof(source));
    for (int y=1;y<H-1;y++) {
        for (int x=1;x<W-1;x++) {
            int p=y*W+x;
            if (wishes_layers[y][x]==254) continue;
            float center=solid_depth[p];
            int left=fabsf(solid_depth[p-1]-center)>5.0f;
            int right=fabsf(solid_depth[p+1]-center)>5.0f;
            int up=fabsf(solid_depth[p-W]-center)>5.0f;
            int down=fabsf(solid_depth[p+W]-center)>5.0f;
            if (interior) {
                left |= (!source[p-1])!=(!source[p]);
                right |= (!source[p+1])!=(!source[p]);
                up |= (!source[p-W])!=(!source[p]);
                down |= (!source[p+W])!=(!source[p]);
            }
            if ((left && right) || (up && down)) continue;
            if (left+right+up+down==1) {
                int dx=right-left, dy=down-up;
                if (wishes_layers[y+dy][x+dx]==254) continue;
                int l=edge_end(x,y,dx,dy,-1,source);
                int r=edge_end(x,y,dx,dy,1,source);
                if (l*r<0) {
                    unsigned coverage=(unsigned)(l>0?l:r);
                    pixels[p]=field_mix(source[p],source[p+dy*W+dx],coverage);
                }
                continue;
            }
            if (left==right || up==down) continue;
            int dx=left ? -1 : 1, dy=up ? -W : W;
            if (wishes_layers[y][x+dx]==254 || wishes_layers[y+dy/W][x]==254) continue;
            float a=solid_depth[p+dx], b=solid_depth[p+dy];
            if (fabsf(a-b)>4.0f || fabsf(solid_depth[p+dx+dy]-a)>5.0f) continue;
            uint16_t adjacent=field_mix(source[p+dx],source[p+dy],16);
            pixels[p]=field_mix(source[p],adjacent,11);
        }
    }
}
#endif
