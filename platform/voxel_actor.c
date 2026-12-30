#ifdef __APPLE__
#include "voxel_actor.h"
#include <math.h>
#include <stdbool.h>
#include <string.h>

enum { W = 240, H = 160, OAM_COUNT = 128, PAD = 80, LIGHT_W = W + 2 * PAD, LIGHT_H = H + 2 * PAD };
extern uint8_t wishes_layers[H][W], wishes_owner[H][W];
extern uint16_t wishes_actor[H][W], wishes_original_field[H][W];
extern uint8_t gWishesPresentedSprite[OAM_COUNT] __attribute__((weak_import));
extern void WishesActorFlags(uint8_t *) __attribute__((weak_import));

/* In the pinned DramaticShape mod the visible actor is an alpha-tested
 * SpriteBillboards card. The sun sees a second, upright copy of that same
 * frame. These are the camera and sunlight projections of those two cards. */
static int16_t light_height[LIGHT_H][LIGHT_W];

static int light_x(float x, float height)
{
    return PAD + (int)floorf(x + height * 0.85f + 0.5f);
}

static int light_y(float z, float height)
{
    return PAD + (int)floorf(z + height * 0.55f + 0.5f);
}

static int screen_x(int x, int height)
{
    return (int)floorf((float)W * 0.5f + ((float)x - (float)W * 0.5f) / (1.0f - (float)height / 480.0f) + 0.5f);
}

static uint16_t shade(uint16_t colour)
{
    unsigned r = ((colour & 31u) * 23u + 15u) / 32u;
    unsigned g = (((colour >> 5u) & 31u) * 24u + 15u) / 32u;
    unsigned b = (((colour >> 10u) & 31u) * 26u + 15u) / 32u;
    return (uint16_t)(r | (g << 5u) | (b << 10u));
}

void wishes_draw_voxel_actors(uint16_t *pixels, float *depth, int camera_z, const int support[OAM_COUNT])
{
    uint8_t actor_flags[OAM_COUNT] = {0};
    int feet[256], group[OAM_COUNT];
    int origin_z = camera_z - H / 2;
    if (WishesActorFlags)
        WishesActorFlags(actor_flags);
    for (int i = 0; i < 256; ++i)
        feet[i] = -1;
    for (int id = 0; id < OAM_COUNT; ++id) {
        /* Large actors can occupy multiple OAM entries. Use one footing
         * for all their pieces, and keep native field effects independent. */
        group[id] = actor_flags[id] && gWishesPresentedSprite ? (int)gWishesPresentedSprite[id] : OAM_COUNT + id;
    }
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x) {
            unsigned id = wishes_owner[y][x];
            if (id < OAM_COUNT)
                feet[group[id]] = y;
        }

    memset(light_height, 0, sizeof(light_height));
    for (int y = 0; y < H; ++y) {
        for (int x = 0; x < W; ++x) {
            unsigned id = wishes_owner[y][x];
            if (id >= OAM_COUNT || !(actor_flags[id] & WISHES_CAST_SHADOW))
                continue;
            int foot = feet[group[id]] + support[id], height = foot - y;
            if (height <= 0)
                continue;
            int lx = light_x((float)x, (float)height), ly = light_y((float)foot, (float)height);
            if ((unsigned)lx < LIGHT_W && (unsigned)ly < LIGHT_H && light_height[ly][lx] < height)
                light_height[ly][lx] = (int16_t)height;
        }
    }

    /* Recover each receiving surface's elevation from projection y=z-h.
     * This makes the silhouette land on the street, steps or roof beneath
     * its caster and allows a closer surface to intercept the shadow. */
    for (int y = 0; y < H; ++y) {
        for (int x = 0; x < W; ++x) {
            if (wishes_layers[y][x] == 254)
                continue;
            int i = y * W + x;
            float height = depth[i] - (float)(origin_z + y);
            if (!(height >= -16.0f && height < 160.0f))
                height = 0;
            float world_x = (float)W * 0.5f + ((float)x - (float)W * 0.5f) * (1.0f - height / 480.0f);
            int lx = light_x(world_x, height), ly = light_y((float)y + height, height);
            if ((unsigned)lx < LIGHT_W && (unsigned)ly < LIGHT_H && light_height[ly][lx] > 0
                && (float)light_height[ly][lx] > height + 1.0f)
                pixels[i] = shade(pixels[i]);
        }
    }

    for (int y = 0; y < H; ++y) {
        for (int x = 0; x < W; ++x) {
            unsigned id = wishes_owner[y][x];
            if (id >= OAM_COUNT || (actor_flags[id] & WISHES_LIGHT) || wishes_layers[y][x] == 254)
                continue;
            int foot = feet[group[id]] + support[id] + ((actor_flags[id]&WISHES_SEATED) ? 14 : 0);
            float card_depth = (float)(origin_z + foot + 1);
            /* HUD masks and translucent effects are already resolved by
             * Emerald's PPU. Only genuine walking sprites get a 3D card. */
            bool card = actor_flags[id] != 0;
            int height = foot - y;
            int left = card ? screen_x(x, height) : x;
            int right = card ? screen_x(x + 1, height) : x + 1;
            if (left < 0)
                left = 0;
            if (right > W)
                right = W;
            uint16_t material = wishes_layers[y][x] == id ? wishes_original_field[y][x] : wishes_actor[y][x];
            if (card && WishesCharacterColor)
                material=WishesCharacterColor(id,material);
            for (int px = left; px < right; ++px) {
                int i = y * W + px;
                if (wishes_layers[y][px] == 254 || card_depth < depth[i])
                    continue;
                pixels[i] = material;
                depth[i] = card_depth;
            }
        }
    }
}
#endif
