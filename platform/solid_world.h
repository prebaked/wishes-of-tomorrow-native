#ifndef WISHES_SOLID_WORLD_H
#define WISHES_SOLID_WORLD_H
#include <stdint.h>

struct solid_world;
struct solid_world *wishes_read_solids(const char *root, int layout);
void wishes_free_solids(struct solid_world *);
void wishes_bind_floor(struct solid_world *,const uint16_t *,unsigned,unsigned);
const uint8_t *wishes_surface(struct solid_world *);
void wishes_draw_solids(const struct solid_world *world, int camera_x, int camera_z,
                        int z_offset, uint16_t *colour, float *depth);
void wishes_sunlight(const struct solid_world *,int,int,int,uint16_t *,const float *);
void wishes_diorama_solids(const struct solid_world *,float,float,uint16_t *,float *,float);
int wishes_in_voxel_shadow(const struct solid_world *,float,float,float);
#endif
