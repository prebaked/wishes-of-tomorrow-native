/* Run without a game, GPU, or save. See ios/README.md. */
#include <assert.h>
#include <limits.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../../platform/atmosphere.h"
#include "../../platform/diorama.h"

enum { W=240, H=160 };
static int camera_x, camera_z, active;
static int between_frames;
static float field_dx,field_dz;
static uint8_t wishes_layers[H][W];
static uint16_t pixels[W*H], first[W*H];
static float solid_depth[W*H];
#include "../../platform/field_light.h"
#include "../../platform/field_water.h"
#include "../../platform/field_edges.h"
#include "../../platform/field_particles.h"
#define WISHES_TEST_RANDOM
static unsigned draw_count;
static unsigned draw(unsigned bound)
{
    assert(bound);
    return particle_seed(++draw_count)%bound;
}
#include "../../platform/field_wildlife.h"

/* Synthetic test art keeps the standalone suite independent of the game. */
const struct field_art *WishesAmbientArt(enum field_kind kind)
{
    static struct field_art art;
    assert((unsigned)kind<FAUNA_COUNT);
    art.palette[1]=0x7fff;
    for (unsigned d=0;d<3;++d) for (unsigned step=0;step<2;++step) {
        struct field_pose *p=&art.pose[d][step];
        p->width=p->height=20;
        memset(p->texels,1,sizeof(p->texels));
    }
    return &art;
}

static unsigned fake_flags;
unsigned WishesSite(const struct field_region *region,int x,int z)
{
    (void)region;
    assert(x>=0 && z>=0);
    return fake_flags;
}
uint64_t WishesResidents(unsigned key,unsigned night)
{
    (void)key; (void)night;
    return 0;
}

static uint16_t land[AREA_H*AREA_W];
static uint8_t surface[AREA_H*AREA_W];

static void check_routes(void)
{
    struct terrain m={{27,GARDEN,NULL,0},AREA_W,AREA_H,land,surface};
    struct visit v={0};
    unsigned totals[BIOME_COUNT]={0}, diversity[FAUNA_COUNT]={0};
    unsigned actions[9]={0}, grouped=0, short_visits=0, long_visits=0;
    for (unsigned k=0;k<FAUNA_COUNT;k++) assert(preferences[k].zones);
    for (int b=0;b<BIOME_COUNT;b++) {
        m.region.biome=(enum biome)b;
        for (unsigned test=0;test<600;test++) {
            unsigned night=(test%2)*256;
            fake_flags=test%5==1 ? OBSTACLE : 0;
            memset(surface,fake_flags ? 32 : 0,sizeof(surface));
            schedule_visit(&v,&m,40,night);
            if (b==SHELTER) assert(!v.count);
            if (!v.count) continue;
            assert(v.count<=FLOCK && v.duration>0 && v.gap>=240);
            ++totals[b];
            grouped+=v.count>1;
            short_visits+=v.duration<400;
            long_visits+=v.duration>750;
            for (unsigned j=0;j<v.count;j++) {
                const struct patch *p=v.group+j;
                assert((unsigned)p->kind<FAUNA_COUNT);
                ++diversity[p->kind];
                ++actions[p->action];
                if (b==REEF) assert(preferences[p->kind].niche==FISH);
                if (p->action==SWIM) assert(b==REEF || b==SPRING);
                if (p->action==FLIGHT) assert(p->h==32 && p->end_h==32);
                if (p->kind==FAUNA_CLEFFA) assert(night);
                if (p->kind==FAUNA_ROWLET && !night) assert(p->action==WATCH);
                struct sighting a=locate_visitor(p,0,night);
                for (unsigned t=1;t<=p->span;++t) {
                    struct sighting q=locate_visitor(p,t,night);
                    assert(q.face<3 && q.step<2);
                    assert(fabsf(q.x-a.x)<5 && fabsf(q.z-a.z)<5 && fabsf(q.h-a.h)<5);
                    a=q;
                }
            }
        }
    }
    assert(totals[GARDEN]>totals[METROPOLIS]*2 && totals[WOODS]>totals[DUNES]*2);
    assert(grouped && short_visits && long_visits);
    for (unsigned i=0;i<9;i++) assert(actions[i]);
    unsigned kinds=0;
    for (unsigned i=0;i<FAUNA_COUNT;i++) kinds+=diversity[i]>0;
    assert(kinds>=40);
    fake_flags=FORBIDDEN;
    for (int i=0;i<100;i++) { schedule_visit(&v,&m,500,0); assert(!v.count); }
    fake_flags=0;
    memset(surface,0,sizeof(surface));
    m.region.biome=GARDEN;
    struct visit *current=area_for(27,0,0,~0u-10);
    do { schedule_visit(current,&m,~0u-10,0); } while (!current->count);
    unsigned count=draw_count;
    habitat_pass(pixels,15,0,&m,90,80);
    habitat_pass(pixels,16,0,&m,94,84);
    assert(count==draw_count);
    assert(area_for(28,0,0,16)!=current);
    unsigned expiry=current->start+current->duration+current->gap;
    struct visit frozen[CACHE_SIZE];
    memcpy(frozen,population,sizeof(frozen));
    between_frames=1;
    field_dx=0.5f;
    field_dz=-0.5f;
    habitat_pass(pixels,16,0,&m,90,80);
    habitat_pass(pixels,expiry,0,&m,90,80);
    habitat_pass(pixels,expiry,0,&m,-120,18);
    assert(!memcmp(frozen,population,sizeof(frozen)) && count==draw_count);
    between_frames=0;
    field_dx=field_dz=0;
    habitat_pass(pixels,expiry,0,&m,90,80);
    assert(draw_count>count && current->start==expiry);
    memset(population,0,sizeof(population));
}
static void reset(float depth)
{
    memset(pixels,0,sizeof(pixels));
    for (int i=0;i<W*H;i++) solid_depth[i]=depth;
}

static int changed(void)
{
    int count=0;
    for (int i=0;i<W*H;i++) count+=pixels[i]!=0;
    return count;
}

static void check_particles(void)
{
    for (int kind=AIR_CLEAR; kind<=AIR_MIST; ++kind) {
        struct field_atmosphere air={(enum air_kind)kind,0,0};
        reset(600);
        field_particles(pixels,air,420,0);
        int full=changed();
        assert(full>0);
        memcpy(first,pixels,sizeof(first));
        reset(600);
        field_particles(pixels,air,420,0);
        assert(!memcmp(first,pixels,sizeof(first)));
        reset(600);
        field_particles(pixels,air,420,1);
        assert(changed()<=full);
        reset(1);
        field_particles(pixels,air,420,0);
        assert(!changed());
        for (int i=0; i<180; ++i) {
            camera_x=i*7-180;
            camera_z=i*3-97;
            air.night=(unsigned)i*256u/180u;
            reset(480);
            field_particles(pixels,air,~0u-(unsigned)i,i&1);
            for (int j=0; j<W*H; ++j) assert(pixels[j]<=0x7fff);
        }
        camera_x=camera_z=0;
    }
}

int main(void)
{
    for (unsigned i=0; i<32768; ++i) {
        assert(field_mix(i,0,0)==i);
        assert(field_mix(0,i,32)==i);
        assert(field_mix(i,i,17)==i);
    }
    reset(420);
    struct field_atmosphere inside={0};
    light_terrain(pixels,inside,0);
    field_particles(pixels,inside,0,0);
    assert(!changed());
    check_particles();
    check_routes();
    struct patch bird={.kind=FAUNA_FLETCHLING,.action=WATCH,.span=400};
    struct sighting pose=locate_visitor(&bird,60,256);
    reset(1);
    paint_visitor(pixels,&bird,pose,60,256);
    assert(!changed());
    reset(480);
    paint_visitor(pixels,&bird,pose,60,256);
    /* A 20px source at the camera target now occupies 10x10, with
     * the same baseline as before. The contact shadow is seven wide. */
    assert(changed()==107);
    assert(pixels[70*W+115] && pixels[79*W+124]);
    assert(!pixels[69*W+115] && !pixels[79*W+125]);
    memcpy(first,pixels,sizeof(first));
    reset(480);
    paint_visitor(pixels,&bird,pose,60,256);
    assert(!memcmp(first,pixels,sizeof(first)));
    reset(480);
    memset(wishes_layers,254,sizeof(wishes_layers));
    paint_visitor(pixels,&bird,pose,60,256);
    assert(!changed());
    memset(wishes_layers,0,sizeof(wishes_layers));
    bird.action=SWIM;
    pose.submerged=8;
    reset(480);
    paint_visitor(pixels,&bird,pose,60,0);
    assert(pixels[75*W+120] && !pixels[74*W+120]);
    active=54;
    camera_x=camera_z=0;
    reset(420);
    for (int y=0;y<H;y++) for (int x=0;x<W;x++)
        pixels[y*W+x]=(uint16_t)((x+y)%2 ? 0x7fff : 1);
    memcpy(first,pixels,sizeof(first));
    smooth_silhouettes(pixels,0);
    assert(!memcmp(first,pixels,sizeof(first)));
    reset(420);
    for (int y=20;y<H;y++) for (int x=20;x<W;x++) {
        solid_depth[y*W+x]=390;
        pixels[y*W+x]=0x7fff;
    }
    smooth_silhouettes(pixels,0);
    assert(pixels[20*W+20]>0 && pixels[20*W+20]<0x7fff);
    assert(pixels[20*W+21]==0x7fff && pixels[19*W+21]==0);
    /* A short stair step between two opposing turns gets partial
     * coverage. The same run under a text box must remain untouched. */
    for (int protect=0;protect<2;protect++) {
        reset(420);
        for (int x=0;x<W;x++) {
            int top=x<60 ? 51 : x<64 ? 50 : 49;
            for (int y=top;y<H;y++) {
                pixels[y*W+x]=0x7fff;
                solid_depth[y*W+x]=390;
            }
        }
        wishes_layers[50][61]=protect ? 254 : 0;
        smooth_silhouettes(pixels,0);
        assert(pixels[50*W+61]>0);
        assert((pixels[50*W+61]==0x7fff)==protect);
        assert((pixels[49*W+62]==0)==protect);
        assert(pixels[49*W+62]<0x7fff);
        wishes_layers[50][61]=0;
    }
    reset(400);
    has_water=1;
    water[2*W]=1;
    water_depth[2]=400;
    pixels[0]=0x7fff;
    reflect_banks(pixels,16);
    assert(pixels[2*W]!=0);
    pixels[2*W]=0;
    solid_depth[2*W]=360;
    reflect_banks(pixels,16);
    assert(!pixels[2*W]);
    puts("Atmosphere checks passed");
}
