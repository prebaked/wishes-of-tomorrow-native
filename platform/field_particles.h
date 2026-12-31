#ifndef WISHES_FIELD_PARTICLES_H
#define WISHES_FIELD_PARTICLES_H

/* A repeating field of world-space particles. Each has a local clock
 * and trajectory derived from its index. No simulation or game RNG. */
static unsigned particle_seed(unsigned i)
{
    unsigned a = (i+17u)*2654435769u;
    a ^= a >> 16;
    a *= 0x7feb352du;
    return a ^ (a >> 15);
}

static void speck(uint16_t *pixels, int x, int y, float d, uint16_t c, unsigned strength)
{
    if ((unsigned)x>=W || (unsigned)y>=H) return;
    int p=y*W+x;
    if (d<=solid_depth[p] && wishes_layers[y][x]!=254)
        pixels[p]=field_mix(pixels[p],c,strength);
}

static void field_particles(uint16_t *pixels, struct field_atmosphere air,
                            unsigned tick, int economy)
{
    if (air.air==AIR_STILL) return;
    unsigned count=48;
    if (air.air==AIR_RAIN) count=108;
    if (air.air==AIR_SNOW) count=126;
    if (air.air==AIR_CLEAR || air.air==AIR_MIST) count=24;
    if (economy) count/=2;
    for (unsigned i=0; i<count; ++i) {
        unsigned seed=particle_seed(i);
        int firefly=(air.air==AIR_LEAVES || air.air==AIR_CLEAR) && air.night>=128u && (i%3u);
        int rising=air.air==AIR_EMBERS || air.air==AIR_MIST || air.air==AIR_DUST;
        unsigned lifetime=air.air==AIR_RAIN ? 40u : 150u+(seed%190u);
        unsigned age=(tick+(seed>>14))%lifetime;
        float t=((float)age-(between_frames && age ? 0.5f : 0.0f))/(float)lifetime;
        float phase=(float)(seed&255u)*0.02454f+t*6.28318f;
        float sway=sinf(phase);
        float h=firefly ? 15.0f+sway*7.0f : rising ? t*74.0f : (1.0f-t)*116.0f;
        float dx=(float)((((seed>>8)-(unsigned)camera_x)&511u))-256.0f;
        float dz=(float)((((seed>>19)-(unsigned)camera_z)&255u))-128.0f+28.0f;
        dx-=field_dx; dz-=field_dz;
        if (air.air==AIR_RAIN) dx-=t*20.0f;
        else if (air.air==AIR_DUST) dx+=t*82.0f-40.0f;
        else dx+=sway*7.0f+(firefly ? 0.0f : t*19.0f);
        struct diorama_point point=diorama_project(dx,h,dz);
        if (point.x< -8 || point.x>=W+8 || point.y< -8 || point.y>=H+8) continue;
        int x=(int)floorf(point.x), y=(int)floorf(point.y);
        float d=point.d;
        unsigned fade=age<lifetime-age ? age : lifetime-age;
        if (fade>12u || air.air==AIR_RAIN) fade=12u;
        if (firefly) {
            unsigned brightness=(unsigned)(12.0f+10.0f*sway);
            field_glow(pixels,x,y,5,d,0x235f,brightness/3u);
            speck(pixels,x,y,d,0x47ff,brightness+8u);
            speck(pixels,x+1,y,d,0x1f9b,brightness/2u);
        } else if (air.air==AIR_SNOW) {
            /* Near flakes have a dim blue underside. Far flakes stay single pixels. */
            speck(pixels,x,y,d,0x7fff,fade*2u+4u);
            if (d<415.0f) {
                speck(pixels,x+1,y,d,0x7fff,fade+5u);
                speck(pixels,x,y+1,d,0x72d2,fade);
                if (d<345.0f) speck(pixels,x+1,y+1,d,0x7ffc,fade+3u);
            }
        } else if (air.air==AIR_LEAVES) {
            int side=sway<0 ? -1 : 1;
            speck(pixels,x,y,d,0x12ba,2u*fade);
            speck(pixels,x+side,y,d,0x1f3f,2u*fade);
            speck(pixels,x-side,y+1,d,0x0d2e,fade);
        } else if (air.air==AIR_RAIN) {
            if (age>=38u) {
                /* Stop at the ground, then spread into a tiny splash. */
                struct diorama_point ground=diorama_project(dx,0,dz);
                int r=(int)age-37;
                for (int side=-1; side<=1; side+=2)
                    speck(pixels,(int)ground.x+side*r,(int)ground.y-r,ground.d-2,0x7ff8,15);
            } else {
                for (int j=0; j<4; j++) speck(pixels,x+j/3,y-j,d,0x7f94,14u-3u*(unsigned)j);
            }
        } else if (air.air==AIR_EMBERS) {
            field_glow(pixels,x,y,4,d,0x095f,fade/2u);
            speck(pixels,x,y,d,0x1eff,2u*fade);
            speck(pixels,x,y+1,d,0x055f,fade);
        } else if (air.air==AIR_MIST) {
            field_glow(pixels,x,y,14,d,0x7ff9,fade/2u);
        } else {
            speck(pixels,x,y,d,0x57ff,fade);
            if (air.air==AIR_DUST) speck(pixels,x-1,y,d,0x36bf,fade/2u);
        }
    }
}
#endif
