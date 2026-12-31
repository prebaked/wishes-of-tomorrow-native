#ifndef WISHES_FIELD_WATER_H
#define WISHES_FIELD_WATER_H

/* Only reflect the banks on the tagged lower water plane. Retain the
 * actual ray depth so bridges, roofs and changed tiles mask the ripples. */
static uint8_t water[W*H];
static float water_depth[H];
static int has_water;

static void reflect_banks(uint16_t *pixels, unsigned tick)
{
    for (int x=0; x<W; x++) {
        int bank=-1;
        for (int y=0; y<H; y++) {
            int p=y*W+x;
            if (!water[p] || solid_depth[p]!=water_depth[y]) {
                bank=y;
                continue;
            }
            int distance=y-bank;
            if (bank<1 || distance>25 || distance>bank) continue;
            unsigned phase=((unsigned)(y+camera_z)*5u+tick/5u+(unsigned)(x/20))&7u;
            int wave=phase<2u ? 1 : phase>5u ? -1 : 0;
            int u=x+wave, v=bank-distance;
            if ((unsigned)u>=W || wishes_layers[v][u]==254 || water[v*W+u]) continue;
            uint16_t reflected=pixels[v*W+u];
            if (between_frames && tick%5u==0) {
                unsigned prior=(phase+7u)&7u;
                int old=x+(prior<2u ? 1 : prior>5u ? -1 : 0);
                if (old!=u && (unsigned)old<W && wishes_layers[v][old]!=254 && !water[v*W+old])
                    reflected=field_mix(reflected,pixels[v*W+old],16);
            }
            pixels[p]=field_mix(pixels[p],reflected,(unsigned)(26-distance)/2u);
        }
    }
}
#endif
