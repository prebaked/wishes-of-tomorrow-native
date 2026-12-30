/* Intersect orthographic ground rays with boxes. Height has a small horizontal
 * perspective term, leaving the original field grid unchanged at height zero.
 * Rows resolve exact north-up world Z for the subsequent actor pass. */
#ifdef __APPLE__
#include "solid_world.h"
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { W=240, H=160, FOCAL_LENGTH=480, MAX_BOXES=2000000 };
extern uint16_t wishes_background[H][W];
struct box {
    int16_t x0, y0, z0, x1, y1, z1;
    uint16_t top, front, side;
};
_Static_assert(sizeof(struct box)==18,"packed little-endian WVO1 box");
struct solid_world {
    unsigned count;
    int light_x, light_z, light_w, light_h;
    int16_t *light;
    const uint16_t *floor;
    uint8_t *surface;
    unsigned w,h;
    struct box boxes[];
};

void wishes_free_solids(struct solid_world *world)
{
    if (world) { free(world->light); free(world->surface); }
    free(world);
}

void wishes_bind_floor(struct solid_world *world,const uint16_t *floor,unsigned w,unsigned h)
{
    if (world) { world->floor=floor; world->w=w; world->h=h; }
}

/* Build lazily for maps with ambient visitors. Heights come from the
 * actual box footprints, including thin signs, lamps and sloping roofs. */
const uint8_t *wishes_surface(struct solid_world *world)
{
    if (!world || !world->w || !world->h) return NULL;
    if (world->surface) return world->surface;
    uint8_t *surface=calloc((size_t)world->w*world->h,1);
    if (!surface) return NULL;
    for (unsigned i=0;i<world->count;++i) {
        const struct box *b=world->boxes+i;
        if (b->y1<=0) continue;
        uint8_t top=b->y1>255 ? 255 : (uint8_t)b->y1;
        int right=b->x1>(int)world->w ? (int)world->w : b->x1;
        int front=b->z1>(int)world->h ? (int)world->h : b->z1;
        for (int z=b->z0<0 ? 0 : b->z0;z<front;++z) {
            uint8_t *row=surface+(unsigned)z*world->w;
            for (int x=b->x0<0 ? 0 : b->x0;x<right;++x)
                if (row[x]<top) row[x]=top;
        }
    }
    world->surface=surface;
    return surface;
}

static uint16_t sample_top(const struct solid_world *world, int x, int z)
{
    if (!world->floor || (unsigned)x>=world->w || (unsigned)z>=world->h) return 0;
    return world->floor[(unsigned)z*world->w+(unsigned)x]&0x7fffu;
}

/* Light-space coordinates are invariant along a sun ray. Keep the highest
 * voxel on each ray once at load time; the translating camera can then shade
 * visible surfaces, including ordinary animated terrain, with one lookup. */
static void build_sun_map(struct solid_world *world)
{
    int x0=INT_MAX,z0=INT_MAX,x1=INT_MIN,z1=INT_MIN;
    for (unsigned i=0;i<world->count;++i) {
        const struct box *b=&world->boxes[i];
        if (b->y1<=3) continue;
        int l=(int)floorf((float)b->x0+0.85f*(float)b->y0);
        int r=(int)ceilf((float)b->x1+0.85f*(float)b->y1);
        int t=(int)floorf((float)b->z0+0.55f*(float)b->y0);
        int d=(int)ceilf((float)b->z1+0.55f*(float)b->y1);
        if (l<x0) x0=l;
        if (r>x1) x1=r;
        if (t<z0) z0=t;
        if (d>z1) z1=d;
    }
    if (x0>=x1 || z0>=z1 || x1-x0>4096 || z1-z0>4096) return;
    world->light_x=x0; world->light_z=z0;
    world->light_w=x1-x0; world->light_h=z1-z0;
    world->light=calloc((size_t)world->light_w*(size_t)world->light_h,sizeof(*world->light));
    if (!world->light) return;
    for (unsigned i=0;i<world->count;++i) {
        const struct box *b=&world->boxes[i];
        if (b->y1<=3) continue;
        int l=(int)floorf((float)b->x0+0.85f*(float)b->y0);
        int r=(int)ceilf((float)b->x1+0.85f*(float)b->y1);
        int t=(int)floorf((float)b->z0+0.55f*(float)b->y0);
        int d=(int)ceilf((float)b->z1+0.55f*(float)b->y1);
        for (int v=t;v<d;++v) {
            float high=fminf((float)b->y1,((float)(v-b->z0)+0.5f)/0.55f);
            float low=fmaxf((float)b->y0,((float)(v-b->z1)+0.5f)/0.55f);
            int16_t *line=&world->light[(v-z0)*world->light_w];
            for (int u=l;u<r;++u) {
                float h=fminf(high,((float)(u-b->x0)+0.5f)/0.85f);
                if (h>low && h>((float)(u-b->x1)+0.5f)/0.85f &&
                    h>(float)line[u-x0]) line[u-x0]=(int16_t)h;
            }
        }
    }
}

void wishes_sunlight(const struct solid_world *world,int cx,int cz,int offset,uint16_t *pixels,const float *depth)
{
    if (!world || !world->light) return;
    for (int y=0;y<H;++y) for (int x=0;x<W;++x) {
        int pos=y*W+x;
        float z=depth[pos]-(float)offset, h=z-((float)(cz+y-H/2)+0.5f);
        if (z<0.0f || h<-16.0f || h>180.0f) continue;
        float wx=(float)cx+((float)(x-W/2)+0.5f)*(1.0f-h/(float)FOCAL_LENGTH);
        int u=(int)floorf(wx+0.85f*h)-world->light_x;
        int v=(int)floorf(z+0.55f*h)-world->light_z;
        if ((unsigned)u>=(unsigned)world->light_w || (unsigned)v>=(unsigned)world->light_h)
            continue;
        int block=world->light[v*world->light_w+u];
        if (block<=0 || (float)block<h+3.0f) continue;
        unsigned c=pixels[pos];
        unsigned r=((c&31u)*23u+16u)/32u;
        unsigned g=(((c>>5u)&31u)*24u+16u)/32u;
        unsigned b=(((c>>10u)&31u)*27u+16u)/32u;
        pixels[pos]=(uint16_t)(r|(g<<5u)|(b<<10u));
    }
}

struct solid_world *wishes_read_solids(const char *root, int layout)
{
    char path[PATH_MAX], magic[4];
    if (snprintf(path,sizeof(path),"%s/DramaticShape/%d.vox",root,layout)>=(int)sizeof(path))
        return NULL;
    FILE *file=fopen(path,"rb");
    if (!file) return NULL;
    uint32_t count=0;
    struct solid_world *world=NULL;
    if (fread(magic,1,4,file)==4 && memcmp(magic,"WVO1",4)==0 &&
        fread(&count,sizeof(count),1,file)==1 && count<=MAX_BOXES) {
        world=calloc(1,sizeof(*world)+count*sizeof(struct box));
        if (world) {
            world->count=count;
            if (fread(world->boxes,sizeof(struct box),count,file)!=count) {
                free(world);
                world=NULL;
            }
        }
    }
    fclose(file);
    if (world) build_sun_map(world);
    return world;
}

static int first_sample(float boundary)
{
    return (int)ceilf(boundary-0.5f);
}

void wishes_draw_solids(const struct solid_world *world,int cx,int cz,int z_offset,
                        uint16_t *colour,float *depth)
{
    if (!world) return;
    float inverse_x[W];
    for (int x=0;x<W;++x)
        inverse_x[x]=(float)FOCAL_LENGTH/((float)(x-W/2)+0.5f);
    for (unsigned i=0;i<world->count;++i) {
        const struct box *b=&world->boxes[i];
        if (b->z1-b->y0<cz-H/2 || b->z0-b->y1>=cz+H/2 ||
            b->x0>cx+W/2+1 || b->x1<cx-W/2-1 || b->y1>=FOCAL_LENGTH-1)
            continue;
        float near_scale=(float)FOCAL_LENGTH/(float)(FOCAL_LENGTH-b->y1);
        float far_scale=(float)FOCAL_LENGTH/(float)(FOCAL_LENGTH-b->y0);
        int left=b->x0-cx, right=b->x1-cx;
        int x0=first_sample(W/2+(float)left*(left<0?near_scale:far_scale));
        int x1=first_sample(W/2+(float)right*(right<0?far_scale:near_scale));
        if (x0<0) x0=0;
        if (x1>W) x1=W;
        for (int x=x0;x<x1;++x) {
            /* For a fixed screen column the world X varies linearly with
             * elevation. Clip the ray to the two lateral faces first. */
            float x_relative=(float)(x-W/2)+0.5f;
            float t0=(x_relative-(float)left)*inverse_x[x];
            float t1=(x_relative-(float)right)*inverse_x[x];
            float low=fmaxf((float)b->y0,fminf(t0,t1));
            float high=fminf((float)b->y1,fmaxf(t0,t1));
            if (high<=low) continue;
            int top=first_sample((float)(H/2+b->z0-cz)-high);
            int seam=first_sample((float)(H/2+b->z1-cz)-high);
            int bottom=first_sample((float)(H/2+b->z1-cz)-low);
            if (top<0) top=0;
            if (bottom>H) bottom=H;
            uint16_t upper=high<(float)b->y1?b->side:b->top;
            for (int y=top;y<bottom;++y) {
                int pos=y*W+x;
                float z=y<seam?(float)(cz+y-H/2+z_offset)+0.5f+high:(float)(b->z1+z_offset);
                if (z>=depth[pos]) {
                    depth[pos]=z;
                    uint16_t material=y<seam?upper:b->front;
                    if (material==0xffffu)
                        material=sample_top(world,cx+x-W/2,(int)floorf(z)-z_offset);
                    else if ((material&0x8000u)!=0u) {
                        /* Portals retain the game's animated door tile. */
                        float height=(float)b->z1-((float)(cz+y-H/2)+0.5f);
                        int sx=(int)floorf(W/2+x_relative*(1.0f-height/(float)FOCAL_LENGTH));
                        int sy=(int)floorf((float)(322-cz+H/2)-height);
                        if ((unsigned)sx<W && (unsigned)sy<H)
                            material=wishes_background[sy][sx];
                    }
                    colour[pos]=(uint16_t)(material&0x7fffu);
                }
            }
        }
    }
}
#endif

#ifdef __APPLE__
#include "diorama.h"
#include <float.h>

static inline int pixel_edge(float coord)
{
    if (coord<0.0f) return 0;
    if (coord>4096.0f) return 4096;
    return (int)(coord+0.49999f);
}

/* Project a box onto each visible scanline. At fixed screen Y camera
 * distance is linear in world Z and elevation. Intersect the ray with
 * the Z and height slabs once per row, then clip X for each covered
 * pixel. The closest ray entry identifies the actual colored box face. */
/* The WVO1 cache predates semantic material tags. Match only the raised
 * needle and snow clusters authored by MapModel.tree, including its tip.
 * Walls, ground, trunk and the collision map stay fixed. */
static float crown_flex(const struct box *b)
{
    if (b->y0<18 || b->y1>56) return 0;
    int width=b->x1-b->x0, length=b->z1-b->z0;
    if (width==3 && length==3 && b->top==0x7bbd && b->front==0x7799) return 1;
    if (width!=2 || length!=2 || b->y1-b->y0>4) return 0;
    if (b->top!=0x7bbd && b->top!=0x7799 && b->top!=0x6f35 && b->top!=0x72cf)
        return 0;
    return (float)(b->y0-18)/34.0f;
}

void wishes_diorama_solids(const struct solid_world *world,int cx,int cz,
                           uint16_t *pixels,float *depth,float wind)
{
    if (!world) return;
    const float eye_h=DIORAMA_FOCAL*DIORAMA_SIN;
    const float eye_z=DIORAMA_FOCAL*DIORAMA_COS*DIORAMA_SIN;
    float inv_x[W], inv_h[H], inv_z[H];
    for (int x=0;x<W;++x) inv_x[x]=DIORAMA_FOCAL/((float)x+0.5f-120.0f);
    for (int y=0;y<H;++y) {
        float v=((float)y+0.5f-80.0f)/DIORAMA_FOCAL;
        inv_h[y]=1.0f/(-DIORAMA_SIN-DIORAMA_COS*v);
        inv_z[y]=1.0f/(DIORAMA_SIN*(-DIORAMA_COS+DIORAMA_SIN*v));
    }
    for (unsigned i=0;i<world->count;++i) {
        const struct box *b=&world->boxes[i];
        float l=(float)(b->x0-cx), r=(float)(b->x1-cx);
        float back=(float)(b->z0-cz), front=(float)(b->z1-cz);
        if (r< -310.0f || l>310.0f || back>135.0f || front< -310.0f) continue;
        if (wind!=0.0f) {
            float sway=wind*crown_flex(b);
            l+=sway;
            r+=sway;
        }
        float lo=(float)b->y0, hi=(float)b->y1;
        float maxd=DIORAMA_FOCAL-DIORAMA_COS/DIORAMA_SIN*back-DIORAMA_SIN*lo;
        float mind=DIORAMA_FOCAL-DIORAMA_COS/DIORAMA_SIN*front-DIORAMA_SIN*hi;
        if (maxd<=1.0f) continue;
        int y0=0, y1=H;
        if (mind>1.0f) {
            /* Fractional linear projection is monotone in both axes
             * while d>0; its extrema fall on the four YZ corners. */
            float top=FLT_MAX, bottom=-FLT_MAX;
            for (int k=0;k<4;++k) {
                struct diorama_point a=diorama_project(0,k&1?hi:lo,k&2?front:back);
                if (a.y<top) top=a.y;
                if (a.y>bottom) bottom=a.y;
            }
            y0=pixel_edge(top); y1=pixel_edge(bottom);
            if (y1>H) y1=H;
        }
        for (int y=y0;y<y1;++y) {
            float t_front=(front-eye_z)*inv_z[y];
            float t_top=(hi-eye_h)*inv_h[y];
            float near=fmaxf(1.0f,fmaxf(t_front,t_top));
            float far=fminf((back-eye_z)*inv_z[y],(lo-eye_h)*inv_h[y]);
            if (far<near) continue;
            int x0=pixel_edge(120.0f+DIORAMA_FOCAL*l/(l<0.0f?near:far));
            int x1=pixel_edge(120.0f+DIORAMA_FOCAL*r/(r<0.0f?far:near));
            if (x1>W) x1=W;
            uint16_t face=t_top>=t_front?b->top:b->front;
            for (int x=x0;x<x1;++x) {
                float first=inv_x[x]*(x<W/2?r:l);
                float d=fmaxf(first,near);
                int p=y*W+x;
                if (d>far || d>depth[p]) continue;
                uint16_t color=first>near?b->side:face;
                if (color==0xffffu) {
                    float dx,h,dz;
                    diorama_unproject(x,y,d,&dx,&h,&dz);
                    color=sample_top(world,cx+(int)floorf(dx),cz+(int)floorf(dz));
                } else if (color&0x8000u) {
                    float dx,h,dz;
                    diorama_unproject(x,y,d,&dx,&h,&dz);
                    int sx=(int)floorf(dx+120.0f), sy=(int)floorf((float)(322-cz+80)-h);
                    if ((unsigned)sx<W && (unsigned)sy<H) color=wishes_background[sy][sx];
                }
                pixels[p]=(uint16_t)(color&0x7fffu);
                depth[p]=d;
            }
        }
    }
}

int wishes_in_voxel_shadow(const struct solid_world *world,float x,float h,float z)
{
    if (!world || !world->light) return 0;
    int u=(int)floorf(x+0.85f*h)-world->light_x;
    int v=(int)floorf(z+0.55f*h)-world->light_z;
    if ((unsigned)u>=(unsigned)world->light_w || (unsigned)v>=(unsigned)world->light_h)
        return 0;
    int height=world->light[v*world->light_w+u];
    return height>0 && (float)height>h+3.0f;
}
#endif
