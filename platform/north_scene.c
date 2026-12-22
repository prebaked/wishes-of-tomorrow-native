#ifdef __APPLE__
#include <mach-o/dyld.h>
#include <stdint.h>
#include <float.h>
#include "solid_world.h"
#include "voxel_actor.h"
#include "diorama.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>
#include <SDL_timer.h>

enum { W = 240, H = 160 };
extern uint8_t wishes_layers[H][W], wishes_owner[H][W];
extern uint16_t wishes_background[H][W];
extern uint16_t wishes_actor[H][W];
extern uint8_t gWishesPresentedSprite[128] __attribute__((weak_import));
extern int WishesPerchedSprite(void) __attribute__((weak_import));
extern uint16_t WishesSceneLayout(int *,int *,int *,int *) __attribute__((weak_import));
struct scene {
    int id;
    struct solid_world *solids;
    unsigned w,h;
    uint16_t *colour,*floor;
    int16_t *z;
    int8_t *tx,*ty;
    uint8_t *light;
};
static struct scene scenes[]={{.id=786},{.id=54},{.id=789}};
static int initialized, active, camera_x, camera_z, hidden, visible;

static void load(struct scene *s,const char *root)
{
    s->solids=wishes_read_solids(root,s->id);
    char path[PATH_MAX];
    if (snprintf(path,sizeof(path),"%s/DramaticShape/%d.scene",root,s->id)>=(int)sizeof(path)) return;
    FILE *f=fopen(path,"rb");
    if (!f) return;
    uint32_t dims[2];
    if (fread(dims,sizeof(dims),1,f)==1 && dims[0] && dims[0]<=2048 && dims[1] && dims[1]<=2048) {
        size_t n=(size_t)dims[0]*dims[1];
        s->colour=malloc(n*2);s->z=malloc(n*2);s->tx=malloc(n);s->ty=malloc(n);s->light=malloc(n);
        if (s->colour && s->z && s->tx && s->ty && s->light && fread(s->colour,2,n,f)==n &&
            fread(s->z,2,n,f)==n && fread(s->tx,1,n,f)==n && fread(s->ty,1,n,f)==n && fread(s->light,1,n,f)==n) {
            s->w=dims[0];s->h=dims[1];
        }
    }
    fclose(f);
    if (!s->w || snprintf(path,sizeof(path),"%s/DramaticShape/%d.floor",root,s->id)>=(int)sizeof(path))
        return;
    f=fopen(path,"rb");
    if (f) {
        size_t n=(size_t)s->w*s->h;
        if (fread(dims,sizeof(dims),1,f)==1 && dims[0]==s->w && dims[1]==s->h) {
            s->floor=malloc(n*sizeof(*s->floor));
            if (s->floor && fread(s->floor,sizeof(*s->floor),n,f)!=n) {
                free(s->floor);
                s->floor=NULL;
            }
        }
        fclose(f);
    }

}

static uint16_t blend(uint16_t a,int b,int k)
{
    unsigned result=0;
    for(int shift=0;shift<=10;shift+=5)
        result|=(unsigned)((((a>>shift)&31)*(16-k)+((b>>shift)&31)*k)/16)<<shift;
    return (uint16_t)result;
}

static float solid_depth[W*H];
static uint16_t solid_colour[W*H];
uint16_t wishes_original_field[H][W];

/* Draw both sides of a seamless map connection in the current map's
 * coordinate system, including crowns and rooflines reaching over the seam. */
static void draw_models(const struct scene *s)
{
    for (int i=0;i<W*H;++i) solid_depth[i]=-FLT_MAX;
    wishes_draw_solids(s->solids,camera_x,camera_z,0,solid_colour,solid_depth);
    if (s==scenes && camera_z<H/2+96) {
        int offset=(int)scenes[2].h;
        wishes_draw_solids(scenes[2].solids,camera_x-23*16,camera_z+offset,-offset,solid_colour,solid_depth);
    }
    if (s==&scenes[2] && camera_z>(int)s->h-H/2-96)
        wishes_draw_solids(scenes[0].solids,camera_x+23*16,camera_z-(int)s->h,(int)s->h,solid_colour,solid_depth);
}

static int reference_camera=1;

void WishesToggleCamera(void)
{
    reference_camera=!reference_camera;
}

static struct scene *map_at(struct scene *s,int *x,int *z)
{
    if (s==scenes && *z<0) {
        s=&scenes[2]; *x-=23*16; *z+=(int)s->h;
    } else if (s==&scenes[2] && *z>=(int)s->h) {
        *z-=(int)s->h; *x+=23*16; s=scenes;
    }
    return (unsigned)*x<s->w && (unsigned)*z<s->h && s->floor?s:NULL;
}

static uint16_t floor_at(struct scene *s,int x,int z)
{
    s=map_at(s,&x,&z);
    return s?s->floor[(unsigned)z*s->w+(unsigned)x]:0;
}

/* Ground is sampled at the ray-plane intersection across the entire map.
 * The full terrain texture includes the material under each modeled prop. */
static void diorama_ground(struct scene *s,unsigned tick,uint16_t *pixels)
{
    for (int y=0;y<H;++y) {
        float v=((float)y+0.5f-80.0f)/DIORAMA_FOCAL;
        float ray_h=DIORAMA_SIN+DIORAMA_COS*v;
        float d=DIORAMA_FOCAL*DIORAMA_SIN/ray_h;
        float dz,h,dx;
        diorama_unproject(0,y,d,&dx,&h,&dz);
        int row=camera_z+(int)floorf(dz);
        for (int x=0;x<W;++x) {
            float ray=((float)x+0.5f-120.0f)/DIORAMA_FOCAL;
            int wx=camera_x+(int)floorf(ray*d);
            uint16_t material=floor_at(s,wx,row);
            int pos=y*W+x;
            solid_depth[pos]=d;
            if (material&0x8000u) {
                float dw=d+3.0f/ray_h;
                diorama_unproject(x,y,dw,&dx,&h,&dz);
                wx=camera_x+(int)floorf(dx);
                int wz=camera_z+(int)floorf(dz);
                uint16_t lower=floor_at(s,wx,wz);
                if (lower&0x8000u) {
                    material=lower;
                    unsigned wave=(unsigned)wx+tick/3u+(unsigned)(wz/4)%7u;
                    if (wave%57u<9u && ((unsigned)wz+wave/20u)%19u==0)
                        material=blend(material,0x7fff,3);
                }
                solid_depth[pos]=dw;
            }
            pixels[pos]=(uint16_t)(material&0x7fffu);
        }
    }
}

static void diorama_frame(struct scene *s,unsigned tick,int fade,int colour,
                           uint16_t *pixels,const int support[128])
{
    diorama_ground(s,tick,pixels);
    wishes_diorama_solids(s->solids,camera_x,camera_z,pixels,solid_depth);
    if (s==scenes && camera_z<360)
        wishes_diorama_solids(scenes[2].solids,camera_x-23*16,
                              camera_z+(int)scenes[2].h,pixels,solid_depth);
    if (s==&scenes[2] && camera_z>(int)s->h-200)
        wishes_diorama_solids(scenes[0].solids,camera_x+23*16,
                              camera_z-(int)s->h,pixels,solid_depth);
    wishes_diorama_actors(pixels,solid_depth,camera_x,camera_z,support);
    for (int y=0;y<H;++y) for (int x=0;x<W;++x) {
        int p=y*W+x;
        if (wishes_layers[y][x]==254) {
            pixels[p]=wishes_original_field[y][x];
            continue;
        }
        float dx,height,dz;
        diorama_unproject(x,y,solid_depth[p],&dx,&height,&dz);
        float wx=(float)camera_x+dx, wz=(float)camera_z+dz;
        struct scene *receiver=s;
        if (s==scenes && wz<0) {
            receiver=&scenes[2]; wx-=23*16; wz+=(float)receiver->h;
        } else if (s==&scenes[2] && wz>=(float)s->h) {
            receiver=scenes; wx+=23*16; wz-=(float)s->h;
        }
        unsigned c=pixels[p];
        if (wishes_in_voxel_shadow(receiver->solids,wx,height,wz)) {
            unsigned r=((c&31u)*23u+16u)/32u;
            unsigned g=(((c>>5u)&31u)*24u+16u)/32u;
            unsigned b=(((c>>10u)&31u)*27u+16u)/32u;
            c=r|(g<<5u)|(b<<10u);
        }
        pixels[p]=fade?blend((uint16_t)c,colour,fade):(uint16_t)c;
    }
}

int WishesNorthScene(uint16_t *pixels)
{
    if (!initialized) {
        char root[PATH_MAX];uint32_t n=sizeof(root);
        initialized=1;
        if (!_NSGetExecutablePath(root,&n)) {
            char *end=strrchr(root,'/');
            if (end) {
                *end=0;
                for(size_t i=0;i<sizeof(scenes)/sizeof(*scenes);++i) load(&scenes[i],root);
            }
        }
    }
    static unsigned tick;
    ++tick;
    int fade=0,colour=0;
    active=WishesSceneLayout?WishesSceneLayout(&camera_x,&camera_z,&fade,&colour):0;
    struct scene *s=NULL;
    for(size_t i=0;i<sizeof(scenes)/sizeof(*scenes);++i)
        if (active==scenes[i].id && scenes[i].w) s=&scenes[i];
    if (!s) return 0;
    if (s->solids) {
        memcpy(wishes_original_field,pixels,sizeof(wishes_original_field));
        if (!reference_camera || !s->floor) draw_models(s);
    }
    int feet[128]={0}, foot_x[128]={0}, support[128]={0};
    int perched=WishesPerchedSprite?WishesPerchedSprite():-1;
    hidden=visible=0;
    for(int y=0;y<H;++y) for(int x=0;x<W;++x) {
        unsigned obj=wishes_owner[y][x];
        if(obj<128) {feet[obj]=y; foot_x[obj]=x;}
    }
    if (perched>=0 && gWishesPresentedSprite) {
        for(unsigned id=0;id<128;++id) {
            int x=camera_x-W/2+foot_x[id], y=camera_z-H/2+feet[id];
            if (gWishesPresentedSprite[id]==perched && (unsigned)x<s->w && (unsigned)y<s->h)
                support[id]=s->z[(unsigned)y*s->w+(unsigned)x]-y;
        }
    }
    if (reference_camera && s->floor && s->solids) {
        diorama_frame(s,tick,fade,colour,pixels,support);
        return 1;
    }
    for(int y=0;y<H;++y) {
        int row=camera_z-H/2+y, origin=camera_x-W/2;
        struct scene *part=s;
        if (s==scenes && row<0) {part=&scenes[2];row+=(int)part->h;origin-=23*16;}
        else if(s==&scenes[2] && row>=(int)s->h) {part=scenes;row-=(int)s->h;origin+=23*16;}
        if ((unsigned)row>=part->h) continue;
        for(int x=0;x<W;++x) {
            int wx=origin+x; unsigned obj=wishes_owner[y][x];
            if((unsigned)wx>=part->w || wishes_layers[y][x]==254) continue;
            size_t i=(unsigned)row*part->w+(unsigned)wx;
            int pos=y*W+x;
            if (s->solids) {
                if (solid_depth[pos]!=-FLT_MAX) {
                    uint16_t c=solid_colour[pos];
                    pixels[pos]=fade?blend(c,colour,fade):c;
                    continue;
                }
                solid_depth[pos]=(float)(part->z[i]+camera_z-H/2+y-row);
            }
            if(!s->solids && obj<128 && row+feet[obj]-y+support[obj]+1>=part->z[i]) {
                if(wishes_layers[y][x]!=obj) pixels[y*W+x]=wishes_actor[y][x];
                ++visible; continue;
            }
            if(!s->solids && obj<128) ++hidden;
            int sx=x+part->tx[i], sy=y+part->ty[i];
            if ((unsigned)sx<W && (unsigned)sy<H) {
                unsigned c=wishes_background[sy][sx], k=part->light[i]&127u;
                if(part->light[i]&128u) {
                    /* Two long, world-anchored wave trains cross on the lower
                     * water plane. Use the current field palette as the base. */
                    unsigned phase=(unsigned)wx+tick/3u+((unsigned)row/4u%7u);
                    if ((phase%57u)<9u && ((unsigned)row+phase/20u)%19u==0)
                        k+=6u;
                }
                if(k!=100) {
                    unsigned out=0;
                    for(unsigned shift=0;shift<=10;shift+=5) {
                        unsigned ch=((c>>shift)&31)*k/100;
                        out|=(ch>31?31:ch)<<shift;
                    }
                    c=out;
                }
                pixels[y*W+x]=(uint16_t)c;
            } else pixels[y*W+x]=fade?blend(part->colour[i],colour,fade):part->colour[i];
        }
    }
    if (s->solids) {
        for (unsigned id=0;id<128;++id) {
            if (perched>=0 && gWishesPresentedSprite && gWishesPresentedSprite[id]==perched) {
                float z=solid_depth[feet[id]*W+foot_x[id]];
                if (z>-FLT_MAX)
                    support[id]=(int)z-(camera_z-H/2+feet[id]);
            }
        }
        for (int y=0;y<H;++y) for (int x=0;x<W;++x) {
            unsigned id=wishes_owner[y][x];
            if (id<128 && wishes_layers[y][x]!=254) {
                int pos=y*W+x;
                if (solid_depth[pos]==-FLT_MAX) pixels[pos]=wishes_background[y][x];
                if ((float)(camera_z-H/2+feet[id]+support[id]+1)>=solid_depth[pos]) ++visible;
                else ++hidden;
            }
        }
        wishes_draw_voxel_actors(pixels,solid_depth,camera_z,support);
        wishes_sunlight(s->solids,camera_x,camera_z,0,pixels,solid_depth);
        if (s==scenes && camera_z<H/2+96) {
            int offset=(int)scenes[2].h;
            wishes_sunlight(scenes[2].solids,camera_x-23*16,camera_z+offset,-offset,pixels,solid_depth);
        }
        if (s==&scenes[2] && camera_z>(int)s->h-H/2-96)
            wishes_sunlight(scenes[0].solids,camera_x+23*16,camera_z-(int)s->h,(int)s->h,pixels,solid_depth);
        for (int y=0;y<H;++y) for (int x=0;x<W;++x)
            if (wishes_layers[y][x]==254) pixels[y*W+x]=wishes_original_field[y][x];
    }
    return 1;
}

/* Optional qualification capture. The normal player path opens no files. */
void WishesPresentationProbe(const uint16_t *pixels)
{
    static FILE *timing,*raw;
    static int opened;
    if (!opened) {
        opened=1;
        const char *t=getenv("WISHES_FRAME_TIMES"), *r=getenv("WISHES_FRAME_CAPTURE");
        if(t) timing=fopen(t,"w");
        if(r) raw=fopen(r,"wb");
    }
    if(timing) fprintf(timing,"%llu,%llu,%d,%d,%d,%d,%d\n",
        (unsigned long long)SDL_GetPerformanceCounter(),(unsigned long long)SDL_GetPerformanceFrequency(),
        active,camera_x,camera_z,visible,hidden);
    if(raw) fwrite(pixels,sizeof(*pixels),W*H,raw);
}
#endif
