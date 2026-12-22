/* Orthographic CPU backend for Dramatic Shape's indexed {x,y,z,u,v,shade} mesh.
 * Output is GBA BGR555 so the game's SDL presenter and screenshot path agree. */
#include <math.h>
#include <stdint.h>
#include <stddef.h>

#include "render.h"
struct projected { float x, y, depth; };

static float edge(struct projected a, struct projected b, float x, float y)
{
    return (b.x-a.x)*(y-a.y) - (b.y-a.y)*(x-a.x);
}

void wishes_draw_mesh(const struct vertex *vertices, size_t count,
                      const uint32_t *indices, size_t index_count,
                      const uint16_t *atlas, int atlas_height,
                      float cx, float cy, float cz, float yaw, float pitch,
                      int width, int height, uint16_t *pixels, float *depth)
{
    float sy = sinf(yaw), co = cosf(yaw), sp = sinf(pitch), cp = cosf(pitch);
    /* Negative pitch selects Emerald's north-up cabinet projection. */
    if (pitch < 0) { sp = 1; cp = 1; }
    for (size_t i = 0; i+2 < index_count; i += 3) {
        struct projected p[3];
        const struct vertex *v[3];
        for (int k=0; k<3; ++k) {
            if (indices[i+k] >= count) return;
            v[k] = vertices+indices[i+k];
            float x=v[k]->x-cx, y=v[k]->y-cy, z=v[k]->z-cz;
            float forward=sy*x+co*z;
            p[k]=(struct projected){width*0.5f+co*x-sy*z,
                height*0.5f+sp*forward-cp*y, cp*forward+sp*y};
        }
        float area=edge(p[0],p[1],p[2].x,p[2].y);
        if (fabsf(area)<0.0001f) continue;
        int left=fmaxf(0,floorf(fminf(p[0].x,fminf(p[1].x,p[2].x))));
        int right=fminf(width-1,ceilf(fmaxf(p[0].x,fmaxf(p[1].x,p[2].x))));
        int top=fmaxf(0,floorf(fminf(p[0].y,fminf(p[1].y,p[2].y))));
        int bottom=fminf(height-1,ceilf(fmaxf(p[0].y,fmaxf(p[1].y,p[2].y))));
        for (int y=top; y<=bottom; ++y) for (int x=left; x<=right; ++x) {
            float a=edge(p[1],p[2],x+0.5f,y+0.5f)/area;
            float b=edge(p[2],p[0],x+0.5f,y+0.5f)/area;
            float c=1-a-b;
            if (a<0 || b<0 || c<0) continue;
            float d=a*p[0].depth+b*p[1].depth+c*p[2].depth;
            int pos=y*width+x;
            if (d<depth[pos]) continue;
            int u=(int)((a*v[0]->u+b*v[1]->u+c*v[2]->u)*128);
            int t=(int)((a*v[0]->v+b*v[1]->v+c*v[2]->v)*atlas_height);
            if ((unsigned)u>=128 || (unsigned)t>=(unsigned)atlas_height) continue;
            uint16_t colour=atlas[t*128+u];
            float shade=a*v[0]->shade+b*v[1]->shade+c*v[2]->shade;
            unsigned r=fminf(31,(colour&31)*shade), g=fminf(31,((colour>>5)&31)*shade), bl=fminf(31,((colour>>10)&31)*shade);
            pixels[pos]=(uint16_t)(r|(g<<5)|(bl<<10));
            depth[pos]=d;
        }
    }
}
