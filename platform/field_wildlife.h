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
                                      unsigned night)
{
    const float tau=6.28318531f;
    unsigned phase=v->phase;
    unsigned beat=tick+phase;
    float t=(float)(beat%v->span)/(float)v->span;
    float u=t*2.0f;
    int returning=u>=1.0f;
    if (returning) u-=1.0f;
    float fraction=0, altitude=0, sx=0, sz=0;
    unsigned face=0, step=0, submerged=0;
    unsigned opacity=32;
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
        float theta=tau*t;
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
    if (v->kind==FAUNA_ROWLET && v->action==FLIGHT) {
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

/* At this size a single sample can erase both eyes or a thin wing.
 * Blend the center with four nearby texels, ignoring transparent ink. */
static unsigned visitor_ink(const struct field_art *art,const struct field_pose *p,
                            int i,int j,int w,int h)
{
    int sx=(2*i+1)*p->width/(2*w), sy=(2*j+1)*p->height/(2*h);
    unsigned center=p->texels[sy][sx];
    unsigned count=center ? 2u : 0u;
    unsigned c=art->palette[center];
    unsigned r=(c&31u)*count, g=((c>>5)&31u)*count, b=((c>>10)&31u)*count;
    for (int y=1;y<=3;y+=2) for (int x=1;x<=3;x+=2) {
        unsigned ink=p->texels[(4*j+y)*p->height/(4*h)][(4*i+x)*p->width/(4*w)];
        if (!ink) continue;
        c=art->palette[ink];
        r+=c&31u; g+=(c>>5)&31u; b+=(c>>10)&31u;
        ++count;
    }
    if (count<2) return 0;
    return 0x8000u | (r/count) | ((g/count)<<5) | ((b/count)<<10);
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
    /* Keep ambient silhouettes at three quarters of their former size.
     * Scale around the feet so a perch or waterline stays in place. */
    const float miniature=0.75f;
    float scale=miniature*fminf(0.84f,13.0f/(float)size)*DIORAMA_FOCAL/pt.d;
    int w=(int)roundf(scale*(float)p->width), h=(int)roundf(scale*(float)p->height);
    if (!w || !h) return;
    struct diorama_point foot=diorama_project(a.x,a.ground,a.z);
    int base=(int)floorf(foot.y), mid=(int)floorf(foot.x);
    unsigned dim=(unsigned)fminf(7.0f,(a.h-a.ground)*0.11f);
    int swim=v->action==SWIM && a.submerged;
    if (swim) {
        int r=3+(int)(tick/10u%5u);
        for (int i=-r;i<=r;++i) {
            int j=i*i<r*r/2 ? 2 : 1;
            speck(pixels,mid+i,base+j,foot.d-5,0x7ffb,(unsigned)(9-r)*a.opacity/32u);
            speck(pixels,mid+i,base-j,foot.d-5,0x7ffb,(unsigned)(9-r)*a.opacity/32u);
        }
    } else {
        for (int i=-3;i<=3;++i)
            speck(pixels,mid+i,base,foot.d-3,0x1c64,
                  (12u-dim)*(4u-(unsigned)abs(i))*a.opacity/128u);
    }
    if (v->kind==FAUNA_MAGBY || v->kind==FAUNA_CHINGLING || v->kind==FAUNA_CHINCHOU) {
        unsigned strength=night*a.opacity/(32u*34u);
        for (int j=-6;j<=6;j++) for (int i=-6;i<=6;i++) {
            int f=36-j*j-i*i;
            if (f>0) speck(pixels,x+i,y-3+j,pt.d-4,
                           v->kind==FAUNA_MAGBY ? 0x0d9f : 0x57ff,
                           strength*(unsigned)f/36u);
        }
    }
    /* Sample the tight nontransparent frame, keeping outlines intact.
     * Test geometry per pixel. Actors, encounters and HUD draw afterwards. */
    int cut=(int)roundf(miniature*(float)a.submerged);
    if (swim && cut>h/2) cut=h/2;
    for (int j=0;j<h-cut;++j) {
        for (int i=0;i<w;++i) {
            unsigned ink=visitor_ink(art,p,i,j,w,h);
            if (!ink) continue;
            uint16_t c=field_mix(ink&0x7fffu,0x3825,night/47u);
            speck(pixels,x+i-w/2,y-h+cut+j,pt.d-2.0f,c,a.opacity);
        }
    }
}

/* Validate both travel directions and the resting footprint. A valid
 * endpoint alone cannot guarantee that the path clears a tree or a door. */
static int path_clear(const struct terrain *m,const struct patch *v,unsigned night)
{
    if (v->action==WATCH) return 1;
    int last=-1;
    unsigned flags=0;
    for (unsigned t=0;t<v->span;t+=2) {
        struct sighting a=locate_visitor(v,t,night);
        int x=(int)roundf(a.x), z=(int)roundf(a.z);
        if (x<3 || z<3 || x>=m->w-3 || z>=m->h-3) return 0;
        int tile=(z/16)*m->w+x/16;
        if (tile!=last) { last=tile; flags=site_flags(m,x,z); }
        if (flags&FORBIDDEN) return 0;
        int top=surface_at(m,x,z);
        if (v->action==FLIGHT || v->action==DRIFT) {
            if ((float)top>a.h+1.0f) return 0;
        } else if (v->action==SWIM) {
            if (!(flags&POOL) || (flags&OBSTACLE) || top>3 || (v->h<0 && !(m->floor[z*m->w+x]&0x8000u))) return 0;
        } else if (top>3 || (flags&(OBSTACLE|POOL)) || (v->action==SKATE && !(flags&FROST)))
            return 0;
    }
    return 1;
}

static int route(const struct terrain *m,struct site a,struct patch *v,unsigned night)
{
    v->phase=draw(1000000);
    v->span=310+draw(350);
    v->rise=4+draw(6);
    v->x=a.x; v->z=a.z; v->h=a.h;
    v->end_x=a.x; v->end_z=a.z; v->end_h=a.h;
    if (v->action==WATCH) return 1;
    if (v->action==CIRCLE) {
        v->rise=12+draw(9);
        return path_clear(m,v,night);
    }
    if (v->action==DRIFT) {
        v->h=a.h+21+(int)draw(24);
        v->rise=6+draw(15);
    }
    for (int attempt=0;attempt<10;++attempt) {
        int distance=13+(int)draw(31), spread=12;
        if (v->action==DRIFT || v->action==FLIGHT) {
            distance=44+(int)draw(112);
            spread=54;
        } else if (v->action==SWIM || v->action==SKATE) distance=29+(int)draw(75);
        int x=a.x+(draw(2) ? distance : -distance);
        int z=a.z+(int)draw(2u*(unsigned)spread+1u)-spread;
        struct site b=sample_site(m,x,z);
        if (b.flags&FORBIDDEN) continue;
        if (v->action==FLIGHT) {
            if (!(b.flags&OBSTACLE) || b.h<9) continue;
            v->rise=25+draw(31);
        } else if (v->action==DRIFT) {
            b.h+=22+(int)draw(26);
        } else if (v->action==SWIM) {
            if (!(b.flags&POOL) || b.h!=a.h) continue;
        } else if (b.h!=a.h || b.flags&(POOL|OBSTACLE)) continue;
        v->end_x=b.x; v->end_z=b.z; v->end_h=b.h;
        if (path_clear(m,v,night)) return 1;
    }
    if (v->action==DRIFT || v->action==SWIM) return 0;
    v->end_x=v->x; v->end_z=v->z; v->end_h=v->h;
    v->action=WATCH;
    return 1;
}

static void companions(struct visit *visit,const struct terrain *m,unsigned night)
{
    const struct patch *leader=visit->group;
    int ring=leader->action==CIRCLE;
    unsigned want=ring ? 3u : (draw(100)<(activity[m->region.biome]/3u+3u) ? 2u : 1u);
    if (!ring && (leader->action==FLIGHT || leader->action==WATCH || leader->action==BURROW)) return;
    for (unsigned i=1;i<want;++i) {
        struct patch copy=*leader;
        if (ring) copy.phase+=i*copy.span/3;
        else {
            int offset=draw(2) ? 16 : -16;
            copy.z+=offset;
            copy.end_z+=offset;
            copy.phase+=draw(32);
        }
        if (!path_clear(m,&copy,night)) break;
        visit->group[visit->count++]=copy;
    }
}

/* Cache quiet sectors too. Crossing a seam, turning back or opening a
 * menu must not provide another roll every frame. All intervals are in
 * visible field frames. No device time, saved state or battle RNG. */
static struct visit *area_for(unsigned key,int x,int z,unsigned now)
{
    struct visit *oldest=population;
    for (unsigned i=0;i<CACHE_SIZE;++i) {
        struct visit *v=population+i;
        if (v->valid && v->key==key && v->x==x && v->z==z) {
            v->seen=now;
            return v;
        }
        if (!v->valid || (oldest->valid && now-v->seen>now-oldest->seen)) oldest=v;
    }
    *oldest=(struct visit){.key=key,.seen=now,.x=x,.z=z,.valid=1};
    return oldest;
}

static void schedule_visit(struct visit *visit,const struct terrain *m,unsigned now,unsigned night)
{
    int first=!visit->gap;
    int w=m->w-visit->x, h=m->h-visit->z;
    if (w>AREA_W) w=AREA_W;
    if (h>AREA_H) h=AREA_H;
    unsigned rate=activity[m->region.biome];
    if (m->region.storm) rate=rate*3/5;
    if (night>160 && m->region.biome!=CAVERN && m->region.biome!=BEYOND &&
        m->region.biome!=SUMMIT && m->region.biome!=REEF) rate=rate*4/5;
    unsigned coverage=(unsigned)(w*h)*100u/(AREA_W*AREA_H);
    rate=rate*(coverage+15u)/115u;
    visit->count=0;
    visit->duration=0;
    visit->start=now;
    visit->gap=240+draw(550);
    if (w<16 || h<16 || !rate || draw(100)>=rate) return;
    uint64_t residents=WishesResidents(m->region.key,night);
    for (int attempt=0;attempt<14;++attempt) {
        int x=visit->x+4+(int)draw((unsigned)w-8u);
        int z=visit->z+4+(int)draw((unsigned)h-8u);
        struct site a=sample_site(m,x,z);
        if (a.flags&FORBIDDEN) continue;
        /* Avoid filling the back of an unbroken wall, and favor cover
         * over open paths. Allow the occasional high canopy perch. */
        if (a.flags&OBSTACLE && a.h<25 && !(a.flags&POOL) &&
            surface_at(m,x,z+16)>=a.h && surface_at(m,x-16,z)>=a.h &&
            surface_at(m,x+16,z)>=a.h) continue;
        if ((a.flags&OBSTACLE) && a.h<25 && draw(100)<33) continue;
        if (!a.flags && draw(100)<20) continue;
        /* Neighboring sectors may both be active. Avoid placing a new
         * visitor on top of another visitor's resting place. */
        int crowded=0;
        for (unsigned i=0;i<CACHE_SIZE;++i) {
            const struct visit *other=population+i;
            if (other==visit || !other->valid || other->key!=visit->key ||
                now-other->start>=other->duration) continue;
            for (unsigned j=0;j<other->count;++j) {
                const struct patch *p=other->group+j;
                if ((abs(p->x-a.x)<32 && abs(p->z-a.z)<26) ||
                    (abs(p->end_x-a.x)<32 && abs(p->end_z-a.z)<26)) crowded=1;
            }
        }
        if (crowded) continue;
        enum field_kind k=choose_species(m,a,night,residents);
        if (k==FAUNA_COUNT) continue;
        struct patch *v=visit->group;
        *v=(struct patch){.kind=k,.action=choose_habit(k,a,night)};
        if (!route(m,a,v,night)) continue;
        visit->count=1;
        companions(visit,m,night);
        /* Storms shorten visits. Cover offers longer undisturbed stays.
         * Each visitor has its own speed, starting phase and stop length. */
        unsigned shelter=(a.flags&(GREEN|OBSTACLE)) ? 180u : 0u;
        visit->duration=230+draw(420+3*rate+shelter);
        if (v->action==WATCH) visit->duration+=draw(410);
        if (m->region.storm) visit->duration=visit->duration*3u/4u;
        if (first) visit->start-=draw(visit->duration);
        return;
    }
}

static void habitat_pass(uint16_t *pixels,unsigned now,unsigned night,
                         const struct terrain *m,int cx,int cz)
{
    if (!m->surface || !activity[m->region.biome]) return;
    int x0=cx>300 ? (cx-300)/AREA_W*AREA_W : 0;
    int z0=cz>205 ? (cz-205)/AREA_H*AREA_H : 0;
    for (int z=z0;z<m->h && z<=cz+245;z+=AREA_H) {
        for (int x=x0;x<m->w && x<=cx+300;x+=AREA_W) {
            struct visit *v=NULL;
            if (between_frames) {
                /* Look up without advancing time, touching eviction order,
                 * or scheduling a random visitor before the game tick. */
                for (unsigned n=0;n<CACHE_SIZE;n++) {
                    struct visit *candidate=population+n;
                    if (candidate->valid && candidate->key==m->region.key &&
                        candidate->x==x && candidate->z==z) { v=candidate; break; }
                }
                if (!v) continue;
            } else {
                v=area_for(m->region.key,x,z,now);
                if (now-v->start>=v->duration+v->gap) schedule_visit(v,m,now,night);
            }
            unsigned age=now-v->start;
            if (age>=v->duration) continue;
            unsigned opacity=age<32 ? age : v->duration-age<32 ? v->duration-age : 32;
            for (unsigned i=0;i<v->count;++i) {
                const struct patch *p=v->group+i;
                struct sighting a=locate_visitor(p,age,night);
                if (between_frames) {
                    struct sighting next=locate_visitor(p,age+1u,night);
                    a.x=(a.x+next.x)*0.5f-field_dx;
                    a.z=(a.z+next.z)*0.5f-field_dz;
                    a.h=(a.h+next.h)*0.5f;
                    a.ground=(a.ground+next.ground)*0.5f;
                }
                a.opacity=opacity;
                if (m->region.biome==REEF) a.submerged=0;
                a.x-=(float)cx;
                a.z-=(float)cz;
                if (fabsf(a.x)<185 && a.z<175 && a.z> -160)
                    paint_visitor(pixels,p,a,age,night);
            }
        }
    }
}
#endif
