/* Run without a game, GPU, or save. See ios/README.md. */
#include <assert.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../../platform/atmosphere.h"
#include "../../platform/diorama.h"

enum { W=240, H=160 };
static int camera_x, camera_z, active;
static uint8_t wishes_layers[H][W];
static uint16_t pixels[W*H], first[W*H];
static float solid_depth[W*H];
#include "../../platform/field_light.h"
#include "../../platform/field_water.h"
#include "../../platform/field_edges.h"
#include "../../platform/field_particles.h"
#include "../../platform/field_wildlife.h"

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
    active=786;
    camera_x=260;
    camera_z=345;
    reset(1);
    field_wildlife(pixels,60,256);
    assert(!changed());
    reset(480);
    field_wildlife(pixels,60,256);
    assert(changed()>0 && changed()<150);
    active=54;
    reset(480);
    field_wildlife(pixels,60,256);
    assert(!changed());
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
