#ifndef WISHES_FIELD_LIGHT_H
#define WISHES_FIELD_LIGHT_H

/* Private to north_scene.c. Work on the resolved geometry before drawing
 * actors. Coordinates, colors and depth all refer to the same game frame. */
static inline uint16_t field_mix(unsigned a, unsigned b, unsigned amount)
{
    unsigned rb = ((a & 0x7c1fu) * (32u - amount) + (b & 0x7c1fu) * amount + 0x4010u);
    unsigned g = ((a & 0x03e0u) * (32u - amount) + (b & 0x03e0u) * amount + 0x0200u);
    return (uint16_t)(((rb >> 5) & 0x7c1fu) | ((g >> 5) & 0x03e0u));
}

static void field_glow(uint16_t *pixels, int x, int y, int radius, float depth,
                       uint16_t tint, unsigned strength)
{
    int rr = radius * radius;
    for (int j = -radius; j <= radius; ++j) {
        if ((unsigned)(y+j) >= H) continue;
        for (int i = -radius; i <= radius; ++i) {
            if ((unsigned)(x+i) >= W) continue;
            int falloff = rr - i*i - j*j;
            int p = (y+j)*W+x+i;
            if (falloff <= 0 || solid_depth[p] + 3.0f < depth) continue;
            unsigned a = strength * (unsigned)(falloff*falloff) / (unsigned)(rr*rr);
            pixels[p] = field_mix(pixels[p], tint, a);
        }
    }
}

/* Fixtures use the same world-space anchor as their visible glass.
 * Project its actual pixel rather than the sprite's old top-left anchor. */
static void street_light(uint16_t *pixels, int wx, int wz, int height, unsigned night, int red)
{
    float dx=(float)(wx-camera_x)-field_dx, dz=(float)(wz-camera_z)-field_dz;
    if (!night || fabsf(dx)>170 || fabsf(dz)>160) return;
    struct diorama_point p=diorama_project(dx,(float)height,dz);
    int x=(int)floorf(p.x), y=(int)floorf(p.y);
    if ((unsigned)x>=W || (unsigned)y>=H || solid_depth[y*W+x]<p.d-5.0f) return;
    field_glow(pixels,x,y,14,p.d-6,red ? 0x111f : 0x269f,night/30u);
    field_glow(pixels,x,y,6,p.d-5,red ? 0x111f : 0x2f5f,night/12u);
    field_glow(pixels,x,y,3,p.d-5,red ? 0x399f : 0x63ff,night/9u);
}

/* Fixture centers match the globes built by munen_street.street_furniture. */
static void village_lights(uint16_t *pixels, unsigned night, unsigned tick)
{
    static const int lamps[][2] = {{200,347},{328,347},{568,331},{264,171},{664,251}};
    for (unsigned i = 0; i < sizeof(lamps)/sizeof(*lamps); i++) {
        float dx = (float)(lamps[i][0]-camera_x)-field_dx, dz = (float)(lamps[i][1]-camera_z)-field_dz;
        if (fabsf(dx)>190.0f || fabsf(dz)>155.0f) continue;
        struct diorama_point point = diorama_project(dx,40,dz-2.0f);
        int x=(int)point.x, y=(int)point.y;
        if ((unsigned)x>=W || (unsigned)y>=H || solid_depth[y*W+x]<point.d-8.0f) continue;
        unsigned pulse = ((tick / 12u + i) % 8u) == 0;
        field_glow(pixels,x,y,17,point.d-6.0f,0x2b1f,night/26u);
        field_glow(pixels,x,y,6,point.d-6.0f,0x37df,6u+night/12u+pulse);
        field_glow(pixels,x,y,3,point.d-6.0f,0x63ff,14u+night/16u);
        struct diorama_point foot = diorama_project(dx,0,dz);
        field_glow(pixels,(int)foot.x,(int)foot.y,20,foot.d-20.0f,0x36ff,night/24u);
    }
}

static void light_terrain(uint16_t *pixels, struct field_atmosphere air, unsigned tick)
{
    if (air.air == AIR_STILL) return;
    unsigned dusk = air.night > 128u ? 256u-air.night : air.night;
    for (int y=0; y<H; ++y) {
        unsigned mist = (unsigned)(H-y)*(unsigned)(H-y) / (air.air==AIR_MIST ? 2700u : 6400u);
        for (int x=0; x<W; ++x) {
            int p=y*W+x;
            uint16_t c=pixels[p];
            if (air.village && (c==0x7607 || c==0x7ac8) && air.night>0) {
                /* Only the raised glass materials from scene_voxels.building. */
                float dx,h,dz;
                diorama_unproject(x,y,solid_depth[p],&dx,&h,&dz);
                if (h>3.0f) {
                    pixels[p]=field_mix(c,c==0x7607 ? 0x1a9fu : 0x43dfu,air.night/9u);
                    continue;
                }
            }
            if (air.night) {
                c=field_mix(c,0x3864,air.night/19u);
                if (dusk) c=field_mix(c,0x321f,dusk/25u);
            }
            if (mist) c=field_mix(c,air.air==AIR_EMBERS ? 0x325fu : 0x775bu,mist);
            /* Warm sun-facing silhouettes, cool the first pixel at their feet.
             * A depth break smaller than a step is flat ground. */
            if (y && solid_depth[p-W]-solid_depth[p]>6.0f)
                c=field_mix(c,0x57ff,2u-air.night/128u);
            if (x && solid_depth[p]-solid_depth[p-1]>6.0f)
                c=field_mix(c,0x28a6,2u);
            pixels[p]=c;
        }
    }
    if (air.village) {
        village_lights(pixels,air.night,tick);
        street_light(pixels,536,172,51,air.night,0);
        street_light(pixels,600,172,51,air.night,0);
        street_light(pixels,392,311,26,air.night,0);
        street_light(pixels,440,311,26,air.night,0);
    }
    if (active==791) {
        /* Frostwood Town. The glass is 36 source rows above the base, with 1.08 lift. */
        static const int fixtures[][2]={{17,15},{29,15},{38,11},{33,15},{22,4}};
        for (unsigned i=0;i<sizeof(fixtures)/sizeof(*fixtures);++i)
            street_light(pixels,fixtures[i][0]*16+8,fixtures[i][1]*16+45,39,air.night,0);
    }
    if (active==826) {
        street_light(pixels,136,619,12,air.night,1);
        street_light(pixels,200,619,12,air.night,1);
    }
}
#endif
