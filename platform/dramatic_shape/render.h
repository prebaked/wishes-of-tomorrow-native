#ifndef WISHES_SHAPE_RENDER_H
#define WISHES_SHAPE_RENDER_H
#include <stdint.h>
#include <stddef.h>
struct vertex { float x, y, z, u, v, shade; };
void wishes_draw_mesh(const struct vertex *, size_t, const uint32_t *, size_t,
                      const uint16_t *, int, float, float, float, float, float,
                      int, int, uint16_t *, float *);
#endif
