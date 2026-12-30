#ifdef __APPLE__
#include "diorama.h"
#include "voxel_actor.h"
#include <math.h>
#include <stdint.h>
#include <string.h>

enum { W = 240, H = 160, OWNERS = 128, GROUPS = 256, MARGIN = 80, LIGHT_W = W + 2 * MARGIN, LIGHT_H = H + 2 * MARGIN };
extern uint8_t wishes_layers[H][W], wishes_owner[H][W];
extern uint16_t wishes_actor[H][W], wishes_original_field[H][W];
extern uint8_t gWishesPresentedSprite[OWNERS] __attribute__((weak_import));
extern void WishesActorFlags(uint8_t *) __attribute__((weak_import));

struct card {
    int x0, y0, x1, y1, support, perch, seated;
    float dx, dz;
};
static int16_t light_height[LIGHT_H][LIGHT_W];

static int light_cell(float plane, float height, float slope)
{
    return MARGIN + (int)floorf(plane + height * slope + 0.5f);
}

static void cast_shadows(const struct card *cards, const int *group, const uint8_t *flags)
{
    memset(light_height, 0, sizeof(light_height));
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            unsigned id = wishes_owner[y][x];
            if (id >= OWNERS || !(flags[id] & WISHES_CAST_SHADOW))
                continue;
            const struct card *c = &cards[group[id]];
            /* Upright world-space caster, aligned with its visible frame at the feet. */
            int height = c->y1 - y + c->support, z = c->y1 + c->perch;
            int lx = light_cell((float)x+c->dx, (float)height, 0.85f);
            int lz = light_cell((float)z+c->dz, (float)height, 0.55f);
            if ((unsigned)lx < LIGHT_W && (unsigned)lz < LIGHT_H && light_height[lz][lx] < height)
                light_height[lz][lx] = (int16_t)height;
        }
}

static void receive_shadows(uint16_t *pixels, const float *depth)
{
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x) {
            int i = y * W + x;
            if (wishes_layers[y][x] == 254 || !(depth[i] > 0 && depth[i] < 1024))
                continue;
            float dx, h, dz;
            diorama_unproject(x, y, depth[i], &dx, &h, &dz);
            int lx = light_cell(dx + 120.0f, h, 0.85f), lz = light_cell(dz + 80.0f, h, 0.55f);
            if ((unsigned)lx >= LIGHT_W || (unsigned)lz >= LIGHT_H)
                continue;
            int blocker = light_height[lz][lx];
            if (blocker <= 0 || (float)blocker <= h + 1.0f)
                continue;
            /* Keep contact crisp. The penumbra widens as the blocker rises. */
            unsigned shade = 9;
            if ((float)blocker > h + 4.0f && lx > 0 && lx+1 < LIGHT_W && lz > 0 && lz+1 < LIGHT_H) {
                int radius = ((float)blocker > h + 13.0f && lx > 1 && lx+2 < LIGHT_W
                              && lz > 1 && lz+2 < LIGHT_H) ? 2 : 1;
                shade = 1;
                if ((float)light_height[lz][lx-radius] > h) shade += 2;
                if ((float)light_height[lz][lx+radius] > h) shade += 2;
                if ((float)light_height[lz-radius][lx] > h) shade += 2;
                if ((float)light_height[lz+radius][lx] > h) shade += 2;
            }
            unsigned c = pixels[i];
            unsigned r = ((c & 31u) * (32u-shade) + 15u) / 32u;
            unsigned g = (((c >> 5u) & 31u) * (33u-shade) + 15u) / 32u;
            unsigned b = (((c >> 10u) & 31u) * (32u-shade*2u/3u) + 15u) / 32u;
            pixels[i] = (uint16_t)(r | (g << 5u) | (b << 10u));
        }
}

/* At eye distance d, the alpha-tested card is parallel to the image plane.
 * Inverse sampling keeps single-pixel details contiguous at every distance.
 * The foot pivot is on the exact world surface shared with the scene pass. */
static void draw_card(int index, const struct card *c, const int *group, uint16_t *pixels, float *depth)
{
    int foot = c->y1 + 1;
    float dz = (float)(foot + c->perch) - 80.0f+c->dz;
    struct diorama_point base = diorama_project(0.0f, (float)c->support, dz);
    if (base.d < 4.0f)
        return;
    float scale = DIORAMA_FOCAL / base.d;
    float left = base.x + ((float)c->x0 - 120.0f+c->dx) * scale;
    float top = base.y + (float)(c->y0 - foot) * scale;
    int x0 = (int)fmaxf(0.0f, ceilf(left - 0.5f));
    int y0 = (int)fmaxf(0.0f, ceilf(top - 0.5f));
    int x1 = (int)fminf((float)W, ceilf(left + (float)(c->x1 - c->x0 + 1) * scale - 0.5f));
    int y1 = (int)fminf((float)H, ceilf(base.y - 0.5f));
    /* Let the feet meet their surface. A small eye-space pull avoids
     * quantization stripes at the foot without piercing a wall in front. */
    float d = base.d - (c->seated ? 8.0f : 0.75f);
    for (int y = y0; y < y1; y++) {
        int sy = c->y0 + (int)floorf(((float)y + 0.5f - top) / scale);
        if ((unsigned)sy >= H)
            continue;
        for (int x = x0; x < x1; x++) {
            int i = y * W + x;
            if (wishes_layers[y][x] == 254 || depth[i] < d)
                continue;
            int sx = c->x0 + (int)floorf(((float)x + 0.5f - left) / scale);
            if ((unsigned)sx >= W)
                continue;
            unsigned owner = wishes_owner[sy][sx];
            if (owner >= OWNERS || group[owner] != index)
                continue;
            pixels[i] = wishes_layers[sy][sx] == owner ? wishes_original_field[sy][sx] : wishes_actor[sy][sx];
            if (index<OWNERS && WishesCharacterColor)
                pixels[i]=WishesCharacterColor(owner,pixels[i]);
            depth[i] = d;
        }
    }
}

void wishes_diorama_actors(uint16_t *pixels, float *depth, int cx, int cz, const int support[OWNERS])
{
    /* The PPU mask is already in camera-local field coordinates. */
    (void)cx;
    (void)cz;
    extern int WishesPerchedSprite(void) __attribute__((weak_import));
    int perched=WishesPerchedSprite?WishesPerchedSprite():-1;
    uint8_t flags[OWNERS] = {0};
    int group[OWNERS];
    struct card cards[GROUPS];
    if (WishesActorFlags)
        WishesActorFlags(flags);
    for (int i = 0; i < GROUPS; i++)
        cards[i] = (struct card){W, H, -1, -1, 0, 0, 0, 0, 0};
    for (int id = 0; id < OWNERS; id++)
        group[id] = flags[id] && gWishesPresentedSprite ? gWishesPresentedSprite[id] : OWNERS + id;
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            unsigned id = wishes_owner[y][x];
            if (id >= OWNERS || (flags[id] & WISHES_LIGHT))
                continue;
            struct card *c = &cards[group[id]];
            if (x < c->x0)
                c->x0 = x;
            if (x > c->x1)
                c->x1 = x;
            if (y < c->y0)
                c->y0 = y;
            c->y1 = y;
            if (flags[id] & WISHES_SEATED) {
                c->seated=1;
                c->support=7;
            }
            if (group[id]==perched) c->perch=support[id];
            if (support[id] > c->support)
                c->support = support[id];
        }
    /* Track sprite identity in screen space so the player stays
     * anchored while camera motion carries the other actors. */
    extern int WishesBetweenFrames(void);
    static struct card previous[OWNERS];
    if (WishesBetweenFrames()) {
        for (int i=0;i<OWNERS;++i) {
            struct card *c=cards+i, *old=previous+i;
            if (old->x1<0 || c->x1<0 || c->x0==0 || c->x1==W-1 ||
                old->x0==0 || old->x1==W-1 || c->support!=old->support) continue;
            float dx=0.25f*(float)(old->x0+old->x1-c->x0-c->x1);
            float dz=0.5f*(float)(old->y1-c->y1);
            if (fabsf(dx)<=4 && fabsf(dz)<=4) { c->dx=dx; c->dz=dz; }
        }
    } else memcpy(previous,cards,sizeof(previous));
    cast_shadows(cards, group, flags);
    receive_shadows(pixels, depth);
    for (int i = 0; i < GROUPS; i++)
        if (cards[i].x1 >= 0)
            draw_card(i, &cards[i], group, pixels, depth);
}
#endif
