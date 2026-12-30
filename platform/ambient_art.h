#ifndef WISHES_AMBIENT_ART_H
#define WISHES_AMBIENT_ART_H

/* Included on the game side of the native field camera. Read only the
 * existing follower sheets and palettes. Never touch OAM, palette RAM,
 * game RNG, Pokédex flags, the wild pack or the engine's sprite allocator. */
#include "decompress.h"
#include "pokemon.h"
#include "constants/event_object_movement.h"
#include "ambient_species.h"

static unsigned AmbientIndex(const u8 *sheet, unsigned side, unsigned x, unsigned y)
{
    unsigned tile = (y/8)*(side/8) + x/8;
    return (sheet[32*tile + 4*(y%8) + (x%8)/2] >> (4*(x%2))) & 15;
}

#define FIELD_ID(name) SPECIES_##name,
static const u16 ambientIds[] = { FIELD_COMPANIONS(FIELD_ID) };
#undef FIELD_ID

const struct field_art *WishesAmbientArt(enum field_kind kind)
{
    static struct field_art cache[FAUNA_COUNT];
    static u8 loaded[FAUNA_COUNT];
    static u32 sheet[6144];
    if ((unsigned)kind >= FAUNA_COUNT) return NULL;
    struct field_art *art = &cache[kind];
    if (loaded[kind]) return loaded[kind] == 1 ? art : NULL;
    loaded[kind] = 2;
    const struct SpeciesInfo *info = &gSpeciesInfo[ambientIds[kind]];
    const struct ObjectEventGraphicsInfo *gfx = &info->overworldData;
    unsigned side = gfx->width;
    if (!info->overworldPalette || !gfx->anims || !gfx->images || !gfx->images->data
        || !gfx->compressed || (side != 32 && side != 64) || gfx->height != side)
        return NULL;
    const u32 *src = (const u32 *)gfx->images->data;
    unsigned bytes = GetDecompressedDataSize(src);
    unsigned stride = side*side/2;
    if (bytes > sizeof(sheet) || bytes < stride || bytes % stride) return NULL;
    DecompressDataWithHeaderWram(src, sheet);
    memcpy(art->palette, info->overworldPalette, sizeof(art->palette));

    static const u8 directions[] = {ANIM_STD_GO_SOUTH, ANIM_STD_GO_WEST, ANIM_STD_GO_EAST};
    for (unsigned d = 0; d < 3; ++d) {
        const union AnimCmd *anim = gfx->anims[directions[d]];
        if (!anim || anim[0].type < 0) return NULL;
        for (unsigned step = 0; step < 2; ++step) {
            const union AnimCmd *pose = &anim[anim[step].type < 0 ? 0 : step];
            unsigned frame = pose->type;
            if (frame >= bytes/stride) return NULL;
            const u8 *image = (const u8 *)sheet + frame*stride;
            unsigned left = side, right = 0, top = side, bottom = 0;
            for (unsigned y = 0; y < side; ++y)
                for (unsigned x = 0; x < side; ++x)
                    if (AmbientIndex(image,side,x,y)) {
                        if (x < left) left = x;
                        if (x > right) right = x;
                        if (y < top) top = y;
                        if (y > bottom) bottom = y;
                    }
            if (left > right) return NULL;
            struct field_pose *p = &art->pose[d][step];
            unsigned w = right-left+1, h = bottom-top+1;
            unsigned scale = (w>h ? w : h)>32 ? 2 : 1;
            p->width = (w+scale-1)/scale;
            p->height = (h+scale-1)/scale;
            for (unsigned y = 0; y < p->height; ++y)
                for (unsigned x = 0; x < p->width; ++x) {
                    unsigned sx = pose->frame.hFlip ? right-x*scale : left+x*scale;
                    p->texels[y][x] = AmbientIndex(image,side,sx,top+y*scale);
                }
        }
    }
    loaded[kind] = 1;
    return art;
}
#endif
