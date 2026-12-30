#ifndef WISHES_VOXEL_ACTOR_H
#define WISHES_VOXEL_ACTOR_H

#include <stdint.h>

enum { WISHES_ACTOR = 1, WISHES_CAST_SHADOW = 2, WISHES_SEATED = 4, WISHES_LIGHT = 8 };

extern uint16_t WishesCharacterColor(unsigned, uint16_t) __attribute__((weak_import));

/* Compose the posed field sprites over the scene's world-Z buffer.
 * support is the elevation of each OAM entry's footing in world pixels. */
void wishes_draw_voxel_actors(uint16_t *pixels, float *depth, int camera_z, const int support[128]);

#endif
