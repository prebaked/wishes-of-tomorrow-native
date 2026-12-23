#ifdef __APPLE__
#include "dramatic_shape/render.h"
#include <float.h>
#include <math.h>
#include <mach-o/dyld.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { WIDTH=240, HEIGHT=160, PIXELS=WIDTH*HEIGHT, SPRITES=128 };
extern uint8_t wishes_layers[HEIGHT][WIDTH];
extern uint16_t WishesVisibleLayout(int *, int *) __attribute__((weak_import));
static uint16_t layout_id;
static struct vertex *vertices;
static uint32_t *indices;
static uint16_t *atlas;
static int16_t *heights;
static uint32_t counts[2], dimensions[2];
static int atlas_height;
static int house_preview;
static float depth[PIXELS];
static uint16_t original[PIXELS];

static FILE *asset(unsigned id, const char *suffix)
{
    char path[PATH_MAX];
    uint32_t size=sizeof(path);
    if (_NSGetExecutablePath(path,&size)) return NULL;
    char *slash=strrchr(path,'/');
    if (!slash) return NULL;
    size_t remaining=sizeof(path)-(size_t)(slash-path);
    int written=snprintf(slash,remaining,"/DramaticShape/%u.%s",id,suffix);
    if (written<0 || (size_t)written>=remaining) return NULL;
    return fopen(path,"rb");
}

static void *read_array(FILE *f, size_t count, size_t size)
{
    void *data=malloc(count*size);
    if (data && fread(data,size,count,f)==count) return data;
    free(data);
    return NULL;
}

static void load_layout(uint16_t id)
{
    free(vertices); free(indices); free(atlas); free(heights);
    vertices=NULL; indices=NULL; atlas=NULL; heights=NULL;
    layout_id=id;
    FILE *f=asset(id,"house");
    house_preview=(f!=NULL);
    if (!f) f=asset(id,"mesh");
    if (!f) return;
    if (fread(counts,sizeof(*counts),2,f)==2 && counts[0]<=8000000 && counts[1]<=12000000) {
        vertices=read_array(f,counts[0],sizeof(*vertices));
        indices=read_array(f,counts[1],sizeof(*indices));
    }
    fclose(f);
    f=asset(id,"atlas");
    if (!f) return;
    if (!fseek(f,0,SEEK_END)) {
        long bytes=ftell(f);
        rewind(f);
        if (bytes>0 && bytes<=128*8192*2 && bytes%256==0) {
            atlas_height=(int)(bytes/256);
            atlas=read_array(f,(size_t)bytes/2,sizeof(*atlas));
        }
    }
    fclose(f);
    if (house_preview) return;
    f=asset(id,"ground");
    if (!f) return;
    if (fread(dimensions,sizeof(*dimensions),2,f)==2 && dimensions[0] && dimensions[1]
        && dimensions[0]<=2048 && dimensions[1]<=2048)
        heights=read_array(f,(size_t)dimensions[0]*dimensions[1],sizeof(*heights));
    fclose(f);
}

static int ground(int x,int z)
{
    int tx=(int)floorf((float)x/16), tz=(int)floorf((float)z/16);
    if ((unsigned)tx>=dimensions[0] || (unsigned)tz>=dimensions[1]) return 0;
    return heights[(unsigned)tz*dimensions[0]+(unsigned)tx];
}

static int voxel_enabled=1;
void WishesToggleVoxel(void)
{
    voxel_enabled=!voxel_enabled;
}

void WishesPresentOverworld(uint16_t *pixels)
{
    int cx,cz;
    extern void WishesWildDraw(uint16_t *, int, int, const int16_t *, int, int) __attribute__((weak_import));
    if (!WishesVisibleLayout) return;
    if (!voxel_enabled) {
        if (WishesWildDraw && WishesVisibleLayout(&cx,&cz))
            WishesWildDraw(pixels,cx,cz,NULL,0,0);
        return;
    }
    extern int WishesNorthScene(uint16_t *);
    if (WishesNorthScene(pixels)) return;
    uint16_t next_layout=WishesVisibleLayout(&cx,&cz);
    if (!next_layout) return;
    if (next_layout!=layout_id) load_layout(next_layout);
    if (!vertices || !indices || !atlas) return;
    if (house_preview) {
        memcpy(original,pixels,sizeof(original));
        for (int i=0;i<PIXELS;++i) depth[i]=-FLT_MAX;
        wishes_draw_mesh(vertices,counts[0],indices,counts[1],atlas,atlas_height,
                         cx,0,cz,0,-1,WIDTH,HEIGHT,pixels,depth);
        for (int i=0;i<PIXELS;++i)
            if (wishes_layers[i/WIDTH][i%WIDTH]!=255) pixels[i]=original[i];
        return;
    }
    if (!heights) return;
    int cy=ground(cx,cz);
    const float yaw=0.22f,pitch=0.92f;
    float co=cosf(yaw),sy=sinf(yaw),sp=sinf(pitch),cp=cosf(pitch);
    memcpy(original,pixels,sizeof(original));
    memset(pixels,0,sizeof(original));
    for (int i=0;i<PIXELS;++i) depth[i]=-FLT_MAX;
    wishes_draw_mesh(vertices,counts[0],indices,counts[1],atlas,atlas_height,
                     cx,cy,cz,yaw,pitch,WIDTH,HEIGHT,pixels,depth);

    struct bounds {int left,right,bottom;} bounds[SPRITES];
    for (int i=0;i<SPRITES;++i) bounds[i]=(struct bounds){WIDTH,-1,-1};
    for (int y=0;y<HEIGHT;++y) for (int x=0;x<WIDTH;++x) {
        unsigned id=wishes_layers[y][x];
        if (id>=SPRITES) continue;
        struct bounds *b=&bounds[id];
        if (x<b->left) b->left=x;
        if (x>b->right) b->right=x;
        b->bottom=y;
    }
    for (int y=0;y<HEIGHT;++y) for (int x=0;x<WIDTH;++x) {
        unsigned id=wishes_layers[y][x];
        if (id>=SPRITES) continue;
        struct bounds b=bounds[id];
        int foot=(b.left+b.right)/2;
        float dx=foot-WIDTH/2, dz=b.bottom-HEIGHT/2;
        float dy=ground(cx+(int)dx,cz+(int)dz)-cy;
        float forward=sy*dx+co*dz;
        int px=(int)lrintf(WIDTH/2+co*dx-sy*dz+x-foot);
        int py=(int)lrintf(HEIGHT/2+sp*forward-cp*dy+y-b.bottom);
        if ((unsigned)px>=WIDTH || (unsigned)py>=HEIGHT) continue;
        int pos=py*WIDTH+px;
        float actor_depth=cp*forward+sp*dy+1;
        if (actor_depth>=depth[pos]) {
            pixels[pos]=original[y*WIDTH+x];
            depth[pos]=actor_depth;
        }
    }
    for (int y=0;y<HEIGHT;++y) for (int x=0;x<WIDTH;++x)
        if (wishes_layers[y][x]==254) pixels[y*WIDTH+x]=original[y*WIDTH+x];
}
#endif
