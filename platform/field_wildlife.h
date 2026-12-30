#ifndef WISHES_FIELD_WILDLIFE_H
#define WISHES_FIELD_WILDLIFE_H
#include "ambient_species.h"
#include "field_habitats.h"

/* The scenery clock is independent of the encounter engine. Both ends
 * of each route stay in map space while the camera moves between them. */
struct sighting {
    float x,z,h,ground;
    unsigned face,step,opacity,submerged;
};

static float eased(float t)
{
    return t*t*(3.0f-2.0f*t);
}

static struct sighting locate_visitor(const struct patch *v, unsigned tick,
                                      unsigned night, unsigned index)
{
    const float tau=6.28318531f;
    /* Different activity clocks for individual sites. Change the length
     * of each stop without changing either endpoint or the game RNG. */
    unsigned phase=particle_seed(index+178u);
    if (v->kind==FAUNA_COTTONEE) phase=127; /* traveling pair */
    unsigned beat=tick+phase;
    float t=(float)(beat%v->span)/(float)v->span;
    float u=t*2.0f;
    int returning=u>=1.0f;
    if (returning) u-=1.0f;
    float fraction=0, altitude=0, sx=0, sz=0;
    unsigned face=0, step=0, submerged=0;
    unsigned opacity=v->cycle==SUN ? (256u-night)/8u : v->cycle==MOON ? night/8u : 32u;
    int moving=0;
    switch (v->action) {
    case FLIGHT: {
        /* Settle and look around at each end. Take off rapidly, bank,
         * then spread the landing over the last few wingbeats. */
        unsigned visit=(beat/v->span)*2u+(unsigned)returning;
        float rest=0.29f+0.19f*(float)(particle_seed(visit+phase)%101u)/100.0f;
        /* A day-roosting Rowlet starts gliding at dusk. Fade the excursion
         * in gradually so the change of hour cannot teleport it. */
        if (u>rest) {
            float s=(u-rest)/(1.0f-rest);
            fraction=eased(s);
            float arc=sinf(0.5f*tau*s);
            altitude=arc*((float)v->rise+1.2f*sinf(tau*5.0f*s));
            sz=arc*(returning ? -12.0f : 12.0f);
            step=(beat/(v->kind==FAUNA_WINGULL ? 22u : 7u))%2u;
            moving=1;
        }
        break;
    }
    case DRIFT:
        fraction=eased(u);
        altitude=(float)v->rise*(0.55f+0.45f*sinf(2.0f*tau*t))+
            2.0f*sinf((float)(beat%126u)*tau/126.0f);
        sz=11.0f*sinf(tau*t);
        step=(beat/(v->kind==FAUNA_CUTIEFLY ? 5u : 13u))%2u;
        moving=1;
        break;
    case BOUNCE:
        if (u>0.36f) {
            float jump=(u-0.36f)/0.64f;
            float bounce=jump*3.0f-floorf(jump*3.0f);
            altitude=4.0f*bounce*(1.0f-bounce)*(float)(v->rise ? v->rise : 5u);
            fraction=jump;
            step=altitude>2.0f;
            moving=v->x!=v->end_x;
        }
        break;
    case FORAGE:
    case BURROW:
        fraction=eased(fminf(1.0f,u*1.65f));
        moving=fraction<1.0f;
        step=moving ? (beat/11u)%2u : (beat%77u)<12u;
        if (v->action==BURROW)
            submerged=(unsigned)fmaxf(0.0f,8.0f*sinf(fraction*0.5f*tau));
        break;
    case SKATE:
        fraction=eased(u);
        moving=1;
        step=(beat/15u)%2u;
        sz=5.0f*sinf(tau*t);
        break;
    case SWIM:
        fraction=eased(u);
        moving=1;
        step=(beat/18u)%2u;
        submerged=(unsigned)(3.5f+1.5f*sinf(4.0f*tau*t));
        break;
    case CIRCLE: {
        float theta=tau*((float)(tick%v->span)/(float)v->span+
                         (float)(index%3u)/3.0f);
        sx=(float)v->rise*cosf(theta);
        sz=(float)v->rise*0.68f*sinf(theta);
        altitude=3.0f*fabsf(sinf(4*theta));
        step=altitude>1.6f;
        face=sinf(theta)>0 ? 1u : 2u;
        break;
    }
    case WATCH:
        step=(beat%160u)<12u;
        break;
    }
    if (moving) face=((v->end_x>v->x)!=returning) ? 2u : 1u;
    else if (!face && beat%251u<70u) face=1u+(beat/251u)%2u;
    if (returning) fraction=1.0f-fraction;
    if (v->kind==FAUNA_ROWLET) {
        float awake=eased(fminf(1.0f,(float)night/128.0f));
        fraction*=awake;
        altitude*=awake;
        sz*=awake;
        if (awake<0.1f) { face=0; step=0; }
        altitude+=4.0f*awake*(1.0f-awake)*42.0f*sinf(3.14159265f*fraction);
    }
    float x=(float)v->x+(float)(v->end_x-v->x)*fraction+sx;
    float z=(float)v->z+(float)(v->end_z-v->z)*fraction+sz;
    float base=(float)v->h+(float)(v->end_h-v->h)*fraction;
    float ground=(v->action==DRIFT || (v->action==FLIGHT && moving)) ? 0.0f : base;
    return (struct sighting){x,z,base+altitude,ground,face,step,opacity,submerged};
}

static void paint_visitor(uint16_t *pixels, const struct patch *v, struct sighting a,
                           unsigned tick, unsigned night)
{
    struct diorama_point pt=diorama_project(a.x,a.h,a.z);
    if (!a.opacity || pt.d<=1 || pt.x< -18 || pt.x>W+18 || pt.y<0 || pt.y>H+22) return;
    int x=(int)floorf(pt.x), y=(int)floorf(pt.y);
    const struct field_art *art=WishesAmbientArt(v->kind);
    if (!art) return;
    const struct field_pose *p=&art->pose[a.face][a.step];
    int size=p->width>p->height ? p->width : p->height;
    if (!size) return;
    float scale=fminf(0.84f,13.0f/(float)size)*DIORAMA_FOCAL/pt.d;
    int w=(int)roundf(scale*(float)p->width), h=(int)roundf(scale*(float)p->height);
    if (!w || !h) return;
    struct diorama_point foot=diorama_project(a.x,a.ground,a.z);
    int base=(int)floorf(foot.y), mid=(int)floorf(foot.x);
    unsigned dim=(unsigned)fminf(7.0f,(a.h-a.ground)*0.11f);
    int swim=v->action==SWIM;
    if (swim) {
        int r=4+(int)(tick/8u%6u);
        for (int i=-r;i<=r;++i) {
            int j=i*i<r*r/2 ? 2 : 1;
            speck(pixels,mid+i,base+j,foot.d-5,0x7ffb,(unsigned)(11-r));
            speck(pixels,mid+i,base-j,foot.d-5,0x7ffb,(unsigned)(11-r));
        }
    } else {
        for (int i=-4;i<=4;++i)
            speck(pixels,mid+i,base,foot.d-3,0x1c64,
                  (12u-dim)*(5u-(unsigned)abs(i))*a.opacity/160u);
    }
    if (v->kind==FAUNA_MAGBY || v->kind==FAUNA_CHINGLING) {
        unsigned strength=night*a.opacity/(32u*34u);
        for (int j=-8;j<=8;j++) for (int i=-8;i<=8;i++) {
            int f=64-j*j-i*i;
            if (f>0) speck(pixels,x+i,y-4+j,pt.d-4,
                           v->kind==FAUNA_MAGBY ? 0x0d9f : 0x57ff,
                           strength*(unsigned)f/64u);
        }
    }
    /* Sample the tight nontransparent frame, keeping outlines intact.
     * Test geometry per pixel. Actors, encounters and HUD draw afterwards. */
    int cut=(int)a.submerged;
    for (int j=0;j<h-cut;++j) {
        int sy=(2*j+1)*p->height/(2*h);
        for (int i=0;i<w;++i) {
            int sx=(2*i+1)*p->width/(2*w);
            unsigned ink=p->texels[sy][sx];
            if (!ink) continue;
            uint16_t c=field_mix(art->palette[ink],0x3825,night/47u);
            speck(pixels,x+i-w/2,y-h+cut+j,pt.d-2.0f,c,a.opacity);
        }
    }
}

static void habitat_pass(uint16_t *pixels, unsigned tick, unsigned night,
                         int map, int cx, int cz)
{
    /* Both versions of Munen have the same baked mesh. */
    int storm=map==814;
    if (storm) map=786;
    for (unsigned i=0;i<sizeof(habitats)/sizeof(*habitats);++i) {
        const struct patch *v=&habitats[i];
        if (v->map!=map) continue;
        if (storm && (v->action==DRIFT || v->action==CIRCLE)) continue;
        struct sighting a=locate_visitor(v,tick,night,i);
        a.x-=(float)cx;
        a.z-=(float)cz;
        if (fabsf(a.x)<185 && a.z<170 && a.z> -160)
            paint_visitor(pixels,v,a,tick,night);
    }
}

static void field_wildlife(uint16_t *pixels, unsigned tick, unsigned night)
{
    habitat_pass(pixels,tick,night,active,camera_x,camera_z);
}
#endif
