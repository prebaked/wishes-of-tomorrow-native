#ifndef WISHES_DIORAMA_H
#define WISHES_DIORAMA_H
#include <stdint.h>
/* A north-up pinhole camera aimed at the player's ground position.
 * Z is scaled so a 16px ground tile at the target retains its native
 * pixel pitch. Eye-space d is positive, with nearer surfaces smaller. */
#define DIORAMA_FOCAL 420.0f
#define DIORAMA_SIN 0.70710678f
#define DIORAMA_COS 0.70710678f
struct diorama_point { float x,y,d; };
static inline struct diorama_point diorama_project(float dx,float h,float dz)
{
    float down=dz-DIORAMA_COS*h;
    float d=DIORAMA_FOCAL-DIORAMA_COS/DIORAMA_SIN*dz-DIORAMA_SIN*h;
    return (struct diorama_point){120.0f+DIORAMA_FOCAL*dx/d,80.0f+DIORAMA_FOCAL*down/d,d};
}
static inline void diorama_unproject(int x,int y,float d,float *dx,float *h,float *dz)
{
    float down=((float)y+0.5f-80.0f)*d/DIORAMA_FOCAL;
    float forward=DIORAMA_FOCAL-d;
    *dx=((float)x+0.5f-120.0f)*d/DIORAMA_FOCAL;
    *h=DIORAMA_SIN*forward-DIORAMA_COS*down;
    *dz=DIORAMA_SIN*(DIORAMA_COS*forward+DIORAMA_SIN*down);
}
/* Keep the native sprite silhouette. Its depth, however, is the ray
 * intersection with the upright plane passing through its feet. At a
 * fixed world Z the ray parameter decreases towards the head. */
static inline float diorama_upright_depth(float dz,int y)
{
    float v=((float)y+0.5f-80.0f)/DIORAMA_FOCAL;
    return (DIORAMA_FOCAL*DIORAMA_COS*DIORAMA_SIN-dz)/
           (DIORAMA_SIN*(DIORAMA_COS-DIORAMA_SIN*v));
}

void wishes_diorama_actors(uint16_t *,float *,int,int,const int [128]);
#endif
