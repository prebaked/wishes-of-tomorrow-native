#ifdef __APPLE__
#include <mach-o/dyld.h>
#include <stdint.h>
#include <float.h>
#include "solid_world.h"
#include "voxel_actor.h"
#include "diorama.h"
#include "atmosphere.h"
extern void WishesAtmosphere(struct field_atmosphere *) __attribute__((weak_import));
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
    uint16_t *colour,*floor,*border;
    unsigned bw,bh;
    int16_t *z;
    int8_t *tx,*ty;
    uint8_t *light,*height;
};
static struct scene scenes[]={{.id=786},{.id=54},{.id=789}};
static char root[PATH_MAX];
static int initialized, active, camera_x, camera_z, hidden, visible;

static void load(struct scene *s,const char *directory)
{
    s->solids=wishes_read_solids(directory,s->id);
    char path[PATH_MAX];
    if (snprintf(path,sizeof(path),"%s/DramaticShape/%d.scene",directory,s->id)>=(int)sizeof(path)) return;
    FILE *f=fopen(path,"rb");
    uint32_t dims[2];
    if (f) {
        if (fread(dims,sizeof(dims),1,f)==1 && dims[0] && dims[0]<=2048 && dims[1] && dims[1]<=2048) {
            size_t n=(size_t)dims[0]*dims[1];
            s->colour=malloc(n*2);s->z=malloc(n*2);s->tx=malloc(n);s->ty=malloc(n);s->light=malloc(n);
            if (s->colour && s->z && s->tx && s->ty && s->light && fread(s->colour,2,n,f)==n &&
                fread(s->z,2,n,f)==n && fread(s->tx,1,n,f)==n && fread(s->ty,1,n,f)==n && fread(s->light,1,n,f)==n) {
                s->w=dims[0];s->h=dims[1];
            }
        }
        fclose(f);
    }
    if (snprintf(path,sizeof(path),"%s/DramaticShape/%d.floor",directory,s->id)>=(int)sizeof(path)) return;
    f=fopen(path,"rb");
    if (!f) return;
    if (fread(dims,sizeof(dims),1,f)==1 && dims[0] && dims[0]<=4096 && dims[1] && dims[1]<=4096 &&
        !(dims[0]%16) && !(dims[1]%16) && (!s->w || (dims[0]==s->w && dims[1]==s->h))) {
        size_t n=(size_t)dims[0]*dims[1];
        s->floor=malloc(n*sizeof(*s->floor));
        if (s->floor && fread(s->floor,2,n,f)==n) {
            s->w=dims[0]; s->h=dims[1];
            s->height=calloc(n/256,1);
            if (s->height && fread(s->height,1,n/256,f)!=n/256) memset(s->height,0,n/256);
            wishes_bind_floor(s->solids,s->floor,s->w,s->h);
        } else { free(s->floor); s->floor=NULL; }
    }
    fclose(f);
    if (snprintf(path,sizeof(path),"%s/DramaticShape/%d.border",directory,s->id)>=(int)sizeof(path)) return;
    f=fopen(path,"rb");
    if (!f) return;
    if (fread(dims,sizeof(dims),1,f)==1 && dims[0] && dims[0]<=256 && dims[1] && dims[1]<=256) {
        size_t n=(size_t)dims[0]*dims[1];
        s->border=malloc(n*sizeof(*s->border));
        if (s->border && fread(s->border,2,n,f)==n) {
            s->bw=dims[0]; s->bh=dims[1];
        } else {free(s->border);s->border=NULL;}
    }
    fclose(f);
}

enum { MAX_LINKS=16 };
extern int WishesNeighbors(int *,int) __attribute__((weak_import));
static struct scene cache[MAX_LINKS+1];
static struct {struct scene *map; int x,z,link;} links[MAX_LINKS];
static int num_links;
static int requested[1+MAX_LINKS*3], requested_count;

static struct scene *lookup(int id)
{
    for (unsigned i=0;i<sizeof(scenes)/sizeof(*scenes);i++)
        if (scenes[i].id==id) return &scenes[i];
    for (int i=0;i<=MAX_LINKS;i++)
        if (cache[i].id==id) return &cache[i];
    for (int i=0;i<=MAX_LINKS;i++) {
        struct scene *s=cache+i;
        int keep=s->id==requested[0];
        for (int k=0;k<requested_count;k++)
            if (s->id==requested[1+3*k]) keep=1;
        if (keep) continue;
        wishes_free_solids(s->solids);
        free(s->floor); free(s->height); free(s->border);
        free(s->colour); free(s->z); free(s->tx); free(s->ty); free(s->light);
        *s=(struct scene){.id=id};
        load(s,root);
        return s;
    }
    return NULL;
}

static struct scene *current_map(int id)
{
    if (!id) return NULL;
    requested[0]=id;
    requested_count=WishesNeighbors?WishesNeighbors(requested+1,MAX_LINKS):0;
    struct scene *s=lookup(id);
    num_links=0;
    for (int i=0;i<requested_count;i++) {
        int *a=requested+1+3*i;
        struct scene *neighbor=lookup(a[0]);
        if (neighbor && neighbor->floor && neighbor->solids) {
            links[num_links].map=neighbor;
            links[num_links].link=i;
            links[num_links].x=a[1]; links[num_links].z=a[2];
            ++num_links;
        }
    }
    return s;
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
    if ((unsigned)*x<s->w && (unsigned)*z<s->h) return s;
    for (int k=0;k<num_links;k++) {
        int u=*x-links[k].x,v=*z-links[k].z;
        struct scene *other=links[k].map;
        if ((unsigned)u<other->w && (unsigned)v<other->h) {
            *x=u; *z=v;
            return other;
        }
    }
    return NULL;
}

// Animated switches, opened paths and generated rooms can alter the map
// after load. Read only changed cells from the live, sprite-free PPU layer.
extern int WishesTileChanged(int,int) __attribute__((weak_import));
static unsigned char changed[12][18];
static int origin_x,origin_z,has_changes;
static void refresh_changes(void)
{
    has_changes=0;
    if (!WishesTileChanged) return;
    origin_x=(int)floorf((float)(camera_x-120)/16.0f);
    origin_z=(int)floorf((float)(camera_z-80)/16.0f);
    for(int j=0;j<12;j++) for(int i=0;i<18;i++) {
        changed[j][i]=(unsigned char)WishesTileChanged(origin_x+i,origin_z+j);
        has_changes|=changed[j][i];
    }
}

static int changed_cell(int x,int z)
{
    if (!has_changes || x<0 || z<0) return 0;
    unsigned i=(unsigned)(x/16-origin_x),j=(unsigned)(z/16-origin_z);
    return i<18 && j<12 && changed[j][i];
}

static int ground_level(struct scene *s,int x,int z)
{
    if (changed_cell(x,z)) return 0;
    s=map_at(s,&x,&z);
    return s && s->height?s->height[(unsigned)(z/16)*(s->w/16)+(unsigned)(x/16)]:0;
}

static uint16_t floor_at(struct scene *s,int x,int z)
{
    struct scene *part=map_at(s,&x,&z);
    if (part) return part->floor[(unsigned)z*part->w+(unsigned)x];
    if (!s->border) return 0;
    int u=x%(int)s->bw, v=z%(int)s->bh;
    if (u<0) u+=(int)s->bw;
    if (v<0) v+=(int)s->bh;
    return s->border[(unsigned)v*s->bw+(unsigned)u];
}

/* Half steps only sample existing state. The real frame owns the
 * simulation, random draws, cooldowns and field clock. */
static int between_frames;
static float field_dx,field_dz;
int WishesBetweenFrames(void) { return between_frames; }
#if defined(__ENVIRONMENT_IPHONE_OS_VERSION_MIN_REQUIRED__) || defined(WISHES_TEST_ADAPTIVE)
extern int wishes_want_midpoint(void);
extern void wishes_submit_midpoint(const uint16_t *);
#else
static int wishes_want_midpoint(void) { return 0; }
static void wishes_submit_midpoint(const uint16_t *pixels) { (void)pixels; }
#endif
extern unsigned frame_count(void) __attribute__((weak_import));
extern uint16_t WishesVisibleLayout(int *,int *) __attribute__((weak_import));

#include "field_light.h"
#include "field_water.h"
#include "field_particles.h"
#include "field_edges.h"
#include "field_wildlife.h"

static void draw_wildlife(struct scene *s,uint16_t *pixels,unsigned now,unsigned night,
                          int link,int x,int z)
{
    struct field_region region=WishesRegion(link);
    if (!activity[region.biome]) return;
    struct terrain m={region,(int)s->w,(int)s->h,s->floor,wishes_surface(s->solids)};
    habitat_pass(pixels,now,night,&m,x,z);
}

/* Ground is sampled at the ray-plane intersection across the entire map.
 * The full terrain texture includes the material under each modeled prop. */
static void diorama_ground(struct scene *s,unsigned tick,uint16_t *pixels)
{
    has_water=0;
    memset(water,0,sizeof(water));
    for (int y=0;y<H;++y) {
        float v=((float)y+0.5f-80.0f)/DIORAMA_FOCAL;
        float ray_h=DIORAMA_SIN+DIORAMA_COS*v;
        float d=DIORAMA_FOCAL*DIORAMA_SIN/ray_h;
        float dz,h,dx;
        diorama_unproject(0,y,d,&dx,&h,&dz);
        float world_z=dz+field_dz;
        int row=camera_z+(int)floorf(world_z);
        float fz=world_z-floorf(world_z);
        int step_z=fz<0.5f ? -1 : 1;
        unsigned az=texel_weight(fz);
        for (int x=0;x<W;++x) {
            float ray=((float)x+0.5f-120.0f)/DIORAMA_FOCAL;
            float world_x=ray*d+field_dx;
            int wx=camera_x+(int)floorf(world_x);
            uint16_t material=floor_at(s,wx,row);
            int pos=y*W+x;
            solid_depth[pos]=d;
            if (material&0x8000u) {
                float dw=d+3.0f/ray_h;
                diorama_unproject(x,y,dw,&dx,&h,&dz);
                wx=camera_x+(int)floorf(dx+field_dx);
                int wz=camera_z+(int)floorf(dz+field_dz);
                uint16_t lower=floor_at(s,wx,wz);
                if (lower&0x8000u) {
                    material=lower;
                    has_water=1;
                    water[pos]=1;
                    water_depth[y]=dw;
                    unsigned wave=(unsigned)wx+tick/3u+(unsigned)(wz/4)%7u;
                    int shine=wave%57u<9u && ((unsigned)wz+wave/20u)%19u==0;
                    int strength=shine ? 3 : 0;
                    if (between_frames && tick%3u==0) {
                        --wave;
                        int prior=wave%57u<9u && ((unsigned)wz+wave/20u)%19u==0;
                        if (prior!=shine) strength=prior ? 1 : 2;
                    }
                    if (strength) material=blend(material,0x7fff,strength);
                }
                solid_depth[pos]=dw;
            }
            if (!(material&0x8000u)) {
                float fx=world_x-floorf(world_x);
                unsigned ax=texel_weight(fx);
                int step_x=fx<0.5f ? -1 : 1;
                uint16_t a=material;
                if (ax) a=terrain_mix(a,floor_at(s,wx+step_x,row),ax);
                if (az) {
                    uint16_t b=floor_at(s,wx,row+step_z);
                    if (ax) b=terrain_mix(b,floor_at(s,wx+step_x,row+step_z),ax);
                    a=terrain_mix(a,b,az);
                }
                material=a;
            }
            pixels[pos]=(uint16_t)(material&0x7fffu);
        }
    }
}

static struct scene *wild_scene;
static float wild_z;
int WishesWildProject(int x,int z,int *sx,int *sy)
{
    if (!wild_scene) return 0;
    float height=(float)ground_level(wild_scene,x,z-5);
    /* The encounter renderer owns one pack slot. Reject jumps on
     * respawn, then interpolate its world position before projection. */
    static int last_x,last_z;
    static unsigned last_tick;
    float dx=(float)(x-camera_x)-field_dx, dz=(float)(z-camera_z)-field_dz;
    if (between_frames && frame_count && frame_count()-last_tick==1u &&
        abs(x-last_x)<=4 && abs(z-last_z)<=4) {
        dx+=0.5f*(float)(last_x-x); dz+=0.5f*(float)(last_z-z);
    } else if (!between_frames) {
        last_x=x; last_z=z; last_tick=frame_count ? frame_count() : 0u;
    }
    struct diorama_point p=diorama_project(dx,height,dz);
    *sx=(int)floorf(p.x); *sy=(int)floorf(p.y);
    wild_z=dz;
    return (int)(DIORAMA_FOCAL*256.0f/p.d);
}

int WishesWildExposed(int x,int y)
{
    if ((unsigned)x>=W || (unsigned)y>=H) return 0;
    return solid_depth[y*W+x]>=diorama_upright_depth(wild_z,y)-0.8f;
}

/* Mark both projected field samples for edge-aware presentation.
 * The frame loop clears this before each regular frame. */
int wishes_angled_frame;

static void diorama_frame(struct scene *s,unsigned tick,int fade,int colour,
                           uint16_t *pixels,const int support[128])
{
    wishes_angled_frame=1;
    static unsigned slow_frames;
    uint64_t start=SDL_GetPerformanceCounter();
    struct field_atmosphere air = {0};
    if (WishesAtmosphere) WishesAtmosphere(&air);
    float wind=0.0f;
    if (air.air==AIR_SNOW) {
        float phase=((float)(tick%1440u)-0.5f*(float)between_frames)*0.004363323f;
        wind=0.90f*sinf(phase*5.0f)+0.28f*sinf(phase*11.0f);
    }
    diorama_ground(s,tick,pixels);
    wishes_diorama_solids(s->solids,(float)camera_x+field_dx,(float)camera_z+field_dz,pixels,solid_depth,wind);
    for (int k=0;k<num_links;k++) {
        int x=camera_x-links[k].x,z=camera_z-links[k].z;
        struct scene *other=links[k].map;
        if (x>=-200 && x<(int)other->w+200 && z>=-160 && z<(int)other->h+160)
            wishes_diorama_solids(other->solids,(float)x+field_dx,(float)z+field_dz,pixels,solid_depth,wind);
    }
    if (has_changes) {
        for(int y=0;y<H;y++) {
            float v=((float)y+0.5f-80.0f)/DIORAMA_FOCAL;
            float d=DIORAMA_FOCAL*DIORAMA_SIN/(DIORAMA_SIN+DIORAMA_COS*v);
            for(int x=0;x<W;x++) {
                float dx,h,dz;
                diorama_unproject(x,y,d,&dx,&h,&dz);
                int u=(int)floorf(dx),z=(int)floorf(dz);
                if ((unsigned)(u+120)>=W || (unsigned)(z+80)>=H ||
                    !changed_cell(u+camera_x,z+camera_z)) continue;
                int pos=y*W+x;
                diorama_unproject(x,y,solid_depth[pos],&dx,&h,&dz);
                if (h>1.0f && !changed_cell(camera_x+(int)floorf(dx),camera_z+(int)floorf(dz))) continue;
                pixels[pos]=wishes_background[z+80][u+120];
                solid_depth[pos]=d;
            }
        }
    }
    light_terrain(pixels,air,tick);
    if (has_water) reflect_banks(pixels,tick);
    static unsigned field_clock;
    if (!between_frames) ++field_clock;
    draw_wildlife(s,pixels,field_clock,air.night,-1,camera_x,camera_z);
    for (int k=0;k<num_links;k++) {
        struct scene *neighbor=links[k].map;
        int x=camera_x-links[k].x, z=camera_z-links[k].z;
        if (x>=-300 && x<(int)neighbor->w+300 && z>=-245 && z<(int)neighbor->h+205)
            draw_wildlife(neighbor,pixels,field_clock,air.night,links[k].link,x,z);
    }
    field_particles(pixels,air,tick,slow_frames>=24u);
    wishes_diorama_actors(pixels,solid_depth,camera_x,camera_z,support);
    extern void WishesWildDraw(uint16_t *,int,int,const int16_t *,int,int) __attribute__((weak_import));
    if (WishesWildDraw && !fade) {
        wild_scene=s;
        WishesWildDraw(pixels,camera_x,camera_z,NULL,-1,0);
        wild_scene=NULL;
    }
    for (int y=0;y<H;++y) for (int x=0;x<W;++x) {
        int p=y*W+x;
        if (wishes_layers[y][x]==254) {
            pixels[p]=wishes_original_field[y][x];
            continue;
        }
        float dx,height,dz;
        diorama_unproject(x,y,solid_depth[p],&dx,&height,&dz);
        float wx=(float)camera_x+field_dx+dx, wz=(float)camera_z+field_dz+dz;
        int ix=(int)floorf(wx), iz=(int)floorf(wz);
        struct scene *receiver=map_at(s,&ix,&iz);
        wx=(float)ix+(wx-floorf(wx)); wz=(float)iz+(wz-floorf(wz));
        unsigned c=pixels[p];
        if (receiver && wishes_in_voxel_shadow(receiver->solids,wx,height,wz)) {
            unsigned r=((c&31u)*23u+16u)/32u;
            unsigned g=(((c>>5u)&31u)*24u+16u)/32u;
            unsigned b=(((c>>10u)&31u)*27u+16u)/32u;
            c=r|(g<<5u)|(b<<10u);
        }
        pixels[p]=fade?blend((uint16_t)c,colour,fade):(uint16_t)c;
    }
    smooth_silhouettes(pixels,air.air==AIR_STILL);
    /* Require sustained pressure before dropping the secondary particles.
     * Ignore map loading, SDL presentation and the game's speed settings. */
    if (between_frames) return;
    uint64_t elapsed=SDL_GetPerformanceCounter()-start;
    uint64_t frequency=SDL_GetPerformanceFrequency();
    if (frequency && elapsed>frequency/100u && slow_frames<120u)
        slow_frames+=3u;
    else if (slow_frames && elapsed<frequency/140u)
        --slow_frames;
}

int WishesNorthScene(uint16_t *pixels)
{
    if (!initialized) {
        uint32_t n=sizeof(root);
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
    struct scene *s=current_map(active);
    if (!s || !s->w || (!s->z && !(s->solids && s->floor))) return 0;
    int pitched=(!s->z || reference_camera) && s->solids && s->floor;
    if (s->solids) {
        memcpy(wishes_original_field,pixels,sizeof(wishes_original_field));
        if (!pitched) draw_models(s);
    }
    int feet[128]={0}, foot_x[128]={0}, first_x[128]={0}, support[128]={0};
    int perched=WishesPerchedSprite?WishesPerchedSprite():-1;
    hidden=visible=0;
    for(int y=0;y<H;++y) for(int x=0;x<W;++x) {
        unsigned obj=wishes_owner[y][x];
        if(obj<128) {if (feet[obj]!=y) first_x[obj]=x; feet[obj]=y; foot_x[obj]=x;}
    }
    if (s->z && perched>=0 && gWishesPresentedSprite) {
        for(unsigned id=0;id<128;++id) {
            int x=camera_x-W/2+foot_x[id], y=camera_z-H/2+feet[id];
            if (gWishesPresentedSprite[id]==perched && (unsigned)x<s->w && (unsigned)y<s->h)
                support[id]=s->z[(unsigned)y*s->w+(unsigned)x]-y;
        }
    }
    if (pitched) {
        refresh_changes();
        for(int id=0;id<128;id++)
            if (feet[id] && !support[id])
                support[id]=ground_level(s,camera_x+(first_x[id]+foot_x[id])/2-120,camera_z+feet[id]-80-5);
        /* Interpolate only consecutive, unlocked field frames in the same
         * layout. Never interpolate through a menu, fade, warp or map seam. */
        static unsigned previous_frame;
        static int previous_map,previous_x,previous_z;
        int cx,cz;
        unsigned number=frame_count ? frame_count() : 0;
        int clean=!fade && WishesVisibleLayout && WishesVisibleLayout(&cx,&cz)==active;
        if (clean && previous_map==active && number-previous_frame==1u &&
            abs(previous_x-camera_x)<=8 && abs(previous_z-camera_z)<=8 &&
            wishes_want_midpoint()) {
            static uint16_t middle[W*H];
            field_dx=0.5f*(float)(previous_x-camera_x);
            field_dz=0.5f*(float)(previous_z-camera_z);
            between_frames=1;
            diorama_frame(s,tick,fade,colour,middle,support);
            between_frames=0;
            field_dx=field_dz=0.0f;
            wishes_submit_midpoint(middle);
        }
        previous_frame=number;
        previous_map=clean ? active : 0;
        previous_x=camera_x;
        previous_z=camera_z;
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
    extern void WishesWildDraw(uint16_t *, int, int, const int16_t *, int, int) __attribute__((weak_import));
    if (WishesWildDraw && !fade)
        WishesWildDraw(pixels,camera_x,camera_z,s->z,(int)s->w,(int)s->h);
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
