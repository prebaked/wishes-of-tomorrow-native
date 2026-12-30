#ifndef WISHES_FIELD_HABITATS_H
#define WISHES_FIELD_HABITATS_H

/* Habitat preferences, not a spawn list. The active map supplies species
 * affinity, ground cover, supports, weather and access restrictions. */
enum habit { WATCH, BOUNCE, FORAGE, FLIGHT, DRIFT, SWIM, SKATE, BURROW, CIRCLE };
enum niche { WALKER, HOPPER, BIRD, FLOATER, AMPHIBIAN, FISH, DIGGER, CLIMBER };
struct preference { unsigned zones; enum niche niche; int dusk; };
#define Z(name) (1u<<(name))
#define PREF(name,move,night,zones) [FAUNA_##name]={zones,move,night}
static const struct preference preferences[FAUNA_COUNT]={
    PREF(FLETCHLING,BIRD,-1,Z(VILLAGE)|Z(MEADOW)|Z(SNOWFIELD)|Z(WOODS)),
    PREF(SWABLU,BIRD,0,Z(PINES)|Z(SNOWFIELD)|Z(VILLAGE)|Z(SUMMIT)),
    PREF(HOPPIP,FLOATER,-1,Z(MEADOW)|Z(GARDEN)|Z(SNOWFIELD)),
    PREF(COTTONEE,FLOATER,-1,Z(MEADOW)|Z(SNOWFIELD)|Z(PINES)|Z(GARDEN)),
    PREF(SEWADDLE,CLIMBER,-1,Z(WOODS)|Z(GARDEN)|Z(MEADOW)),
    PREF(IGGLYBUFF,HOPPER,0,Z(SNOWFIELD)|Z(VILLAGE)|Z(GARDEN)),
    PREF(SENTRET,CLIMBER,0,Z(SNOWFIELD)|Z(VILLAGE)|Z(WOODS)|Z(MEADOW)),
    PREF(AZURILL,AMPHIBIAN,-1,Z(GARDEN)|Z(COAST)|Z(MEADOW)|Z(VILLAGE)|Z(SPRING)),
    PREF(SPHEAL,AMPHIBIAN,0,Z(FROZEN)|Z(PINES)|Z(SNOWFIELD)),
    PREF(SWINUB,WALKER,0,Z(PINES)|Z(SNOWFIELD)|Z(FROZEN)|Z(SUMMIT)),
    PREF(SMOOCHUM,HOPPER,0,Z(FROZEN)|Z(SUMMIT)|Z(PINES)),
    PREF(CLEFFA,HOPPER,1,Z(SUMMIT)|Z(SHRINE)|Z(GARDEN)),
    PREF(ROWLET,BIRD,1,Z(WOODS)|Z(GARDEN)),
    PREF(TOGEPI,HOPPER,-1,Z(VILLAGE)|Z(SHRINE)|Z(GARDEN)),
    PREF(PICHU,CLIMBER,0,Z(METROPOLIS)|Z(VILLAGE)|Z(GARDEN)|Z(WOODS)),
    PREF(BUDEW,WALKER,-1,Z(WOODS)|Z(GARDEN)|Z(MEADOW)|Z(SHRINE)),
    PREF(TEDDIURSA,WALKER,0,Z(WOODS)|Z(GARDEN)|Z(PINES)),
    PREF(BONSLY,WALKER,0,Z(MEADOW)|Z(DUNES)|Z(TRAINING)),
    PREF(CUTIEFLY,FLOATER,-1,Z(GARDEN)|Z(MEADOW)|Z(SHRINE)|Z(WOODS)),
    PREF(WINGULL,BIRD,-1,Z(COAST)),
    PREF(MARILL,AMPHIBIAN,0,Z(COAST)|Z(GARDEN)|Z(MEADOW)|Z(SPRING)),
    PREF(MAGBY,WALKER,0,Z(ASH)|Z(DUNES)),
    PREF(SANDILE,DIGGER,0,Z(DUNES)|Z(ASH)),
    PREF(ARON,WALKER,0,Z(ASH)|Z(CAVERN)),
    PREF(ELEKID,WALKER,0,Z(METROPOLIS)),
    PREF(JOLTIK,CLIMBER,0,Z(METROPOLIS)|Z(CAVERN)|Z(RUINS)),
    PREF(NOIBAT,BIRD,1,Z(CAVERN)|Z(BEYOND)|Z(ASH)),
    PREF(MURKROW,BIRD,1,Z(METROPOLIS)|Z(WOODS)|Z(ASH)|Z(SHRINE)),
    PREF(PIDOVE,BIRD,-1,Z(METROPOLIS)|Z(VILLAGE)),
    PREF(TYROGUE,HOPPER,-1,Z(TRAINING)),
    PREF(VULPIX_ALOLA,WALKER,0,Z(PINES)|Z(SNOWFIELD)|Z(SUMMIT)),
    PREF(SANDSHREW_ALOLA,DIGGER,0,Z(PINES)|Z(SNOWFIELD)|Z(FROZEN)),
    PREF(FOONGUS,WALKER,0,Z(WOODS)|Z(PINES)),
    PREF(CHINGLING,FLOATER,0,Z(SUMMIT)|Z(SHRINE)|Z(TRAINING)|Z(BEYOND)|Z(SPRING)),
    PREF(SNIVY,WALKER,-1,Z(GARDEN)),
    PREF(MUNCHLAX,WALKER,0,Z(GARDEN)|Z(WOODS)),
    PREF(HELIOPTILE,WALKER,-1,Z(DUNES)|Z(METROPOLIS)),
    PREF(ROCKRUFF,WALKER,0,Z(MEADOW)|Z(TRAINING)),
    PREF(SHINX,WALKER,0,Z(SNOWFIELD)|Z(MEADOW)),
    PREF(PSYDUCK,AMPHIBIAN,0,Z(COAST)|Z(MEADOW)|Z(SPRING)),
    PREF(HORSEA,FISH,-1,Z(REEF)|Z(COAST)),
    PREF(CHINCHOU,FISH,1,Z(REEF)|Z(COAST)),
    PREF(FINNEON,FISH,0,Z(REEF)|Z(COAST)),
    PREF(MANTYKE,FISH,-1,Z(REEF)|Z(COAST)),
    PREF(WOOPER,AMPHIBIAN,1,Z(COAST)|Z(WOODS)|Z(MEADOW)|Z(SPRING)),
    PREF(ZUBAT,BIRD,1,Z(CAVERN)|Z(RUINS)),
    PREF(ROGGENROLA,WALKER,0,Z(CAVERN)|Z(ASH)),
    PREF(DUSKULL,FLOATER,1,Z(BEYOND)|Z(SHRINE)|Z(RUINS)),
    PREF(PHANTUMP,FLOATER,1,Z(WOODS)|Z(BEYOND)),
    PREF(LITWICK,WALKER,1,Z(BEYOND)|Z(SHRINE)|Z(CAVERN)|Z(RUINS))
};
#undef PREF
_Static_assert(FAUNA_COUNT<=64,"resident mask capacity");

/* Relative activity per patch of terrain. Long quiet intervals are normal. */
static const unsigned activity[BIOME_COUNT]={
    [SHELTER]=0,[VILLAGE]=25,[METROPOLIS]=14,[MEADOW]=39,[WOODS]=56,
    [GARDEN]=59,[SNOWFIELD]=36,[PINES]=49,[FROZEN]=30,[SUMMIT]=22,
    [CAVERN]=17,[ASH]=16,[DUNES]=14,[COAST]=35,[REEF]=46,[BEYOND]=11,
    [SHRINE]=22,[TRAINING]=22,[SPRING]=19,[RUINS]=9
};
struct patch {
    enum field_kind kind;
    enum habit action;
    int x,z,h,end_x,end_z,end_h;
    unsigned span,rise,phase;
};
struct terrain {
    struct field_region region;
    int w,h;
    const uint16_t *floor;
    const uint8_t *surface;
};
struct site { int x,z,h; unsigned flags; };
enum { AREA_W=192, AREA_H=176, FLOCK=3, CACHE_SIZE=96 };
struct visit {
    unsigned key,seen,start,duration,gap,count;
    int x,z,valid;
    struct patch group[FLOCK];
};
static struct visit population[CACHE_SIZE];

/* System entropy is consumed only at scheduling time. The standalone
 * suite substitutes a repeatable source without a production seed switch. */
#ifndef WISHES_TEST_RANDOM
static unsigned draw(unsigned limit) { return arc4random_uniform(limit); }
#endif

static unsigned site_flags(const struct terrain *m,int x,int z)
{
    if (x<0 || z<0 || x>=m->w || z>=m->h) return FORBIDDEN;
    unsigned f=WishesSite(&m->region,x/16,z/16);
    if (m->floor[z*m->w+x]&0x8000u) f|=POOL;
    if (m->region.biome==FROZEN && !(f&POOL)) f|=FROST;
    if (m->region.biome==SPRING && !(f&OBSTACLE)) f|=POOL;
    if (m->region.biome==REEF) f|=POOL;
    return f;
}

static int surface_at(const struct terrain *m,int x,int z)
{
    if (x<0 || z<0 || x>=m->w || z>=m->h) return 256;
    return m->surface[z*m->w+x];
}

static struct site sample_site(const struct terrain *m,int x,int z)
{
    struct site p={x,z,0,site_flags(m,x,z)};
    if (p.flags&FORBIDDEN) return p;
    if (p.flags&POOL) {
        p.h=(m->floor[z*m->w+x]&0x8000u) ? -3 : 0;
        if ((p.flags&OBSTACLE) || surface_at(m,x,z)>3) p.flags|=FORBIDDEN;
        return p;
    }
    /* Find a real supporting texel even on a narrow lamp or tree crown.
     * Prefer the middle of a plateau over the first corner encountered. */
    int best=INT_MIN;
    for (int j=(z/16)*16;j<(z/16+1)*16;j+=2)
        for (int i=(x/16)*16;i<(x/16+1)*16;i+=2) {
            int top=surface_at(m,i,j);
            int score=top*64-abs(x-i)-abs(z-j);
            if (score>best) { best=score; p.x=i; p.z=j; p.h=top; }
        }
    if (p.h>=8) p.flags|=OBSTACLE;
    else if (p.flags&OBSTACLE || p.h>3) p.flags|=FORBIDDEN;
    else p.h=0;
    return p;
}

static int nearby_water(const struct terrain *m,struct site a)
{
    for (int i=-32;i<=32;i+=16)
        for (int j=-32;j<=32;j+=16)
            if (site_flags(m,a.x+i,a.z+j)&POOL) return 1;
    return 0;
}

static enum field_kind choose_species(const struct terrain *m,struct site a,
                                      unsigned night,uint64_t residents)
{
    enum biome zone=m->region.biome;
    unsigned total=0, weights[FAUNA_COUNT]={0};
    int wet=(a.flags&POOL)!=0, high=(a.flags&OBSTACLE)!=0;
    int shore=wet || nearby_water(m,a);
    int outside=zone==VILLAGE || zone==METROPOLIS || zone==MEADOW ||
                zone==GARDEN || zone==WOODS || zone==COAST || zone==SNOWFIELD;
    int shelf=high && a.h<=18 && zone!=METROPOLIS && zone!=VILLAGE;
    for (unsigned k=0;k<FAUNA_COUNT;++k) {
        const struct preference *p=preferences+k;
        int native=(residents&(UINT64_C(1)<<k))!=0;
        if (zone==REEF && p->niche!=FISH) continue;
        if (wet) {
            if (p->niche!=FISH && p->niche!=AMPHIBIAN && k!=FAUNA_WINGULL) continue;
            if (zone!=COAST && zone!=REEF && !native && p->niche==FISH) continue;
        } else {
            if (p->niche==FISH || (p->niche==AMPHIBIAN && !shore && !(a.flags&FROST))) continue;
            if (high && !shelf && p->niche!=BIRD && p->niche!=CLIMBER && p->niche!=FLOATER) continue;
            if (high && p->niche==AMPHIBIAN) continue;
        }
        int matches=(p->zones&Z(zone))!=0;
        if (!matches && !native && !(outside && (a.flags&SAND) && (p->zones&Z(DUNES))) &&
            !(shore && ((outside && (k==FAUNA_AZURILL || k==FAUNA_WOOPER || k==FAUNA_WINGULL)) ||
                       (zone==CAVERN && k==FAUNA_WOOPER))) &&
            !((a.flags&FROST) && (p->zones&Z(FROZEN)))) continue;
        if (m->region.storm && (k==FAUNA_CUTIEFLY || k==FAUNA_HOPPIP || k==FAUNA_COTTONEE)) continue;
        if (k==FAUNA_CLEFFA && night<96) continue;
        if (k==FAUNA_ROWLET && night<96 && !high) continue;
        unsigned weight=native ? 7u : 2u;
        if (high && p->niche==CLIMBER) weight*=2;
        if (!high && p->niche==BIRD) weight=(weight+1u)/2u;
        if (shelf && (p->niche==WALKER || p->niche==DIGGER)) weight*=2;
        if ((a.flags&GREEN) && (p->zones&Z(WOODS))) weight*=2;
        if ((a.flags&SAND) && (p->zones&Z(DUNES))) weight*=3;
        if (a.flags&FROST && k==FAUNA_SPHEAL) weight*=5;
        if (zone!=CAVERN && zone!=REEF && zone!=BEYOND && p->dusk)
            weight*=1u+(p->dusk>0 ? night : 256u-night)/56u;
        weights[k]=weight;
        total+=weight;
    }
    if (!total) return FAUNA_COUNT;
    unsigned pick=draw(total);
    for (unsigned k=0;k<FAUNA_COUNT;++k) {
        if (pick<weights[k]) return (enum field_kind)k;
        pick-=weights[k];
    }
    return FAUNA_COUNT;
}
#undef Z

static enum habit choose_habit(enum field_kind k,struct site a,unsigned night)
{
    unsigned toss=draw(100);
    if (a.flags&POOL) return k==FAUNA_WINGULL ? DRIFT : SWIM;
    if ((a.flags&OBSTACLE) && preferences[k].niche!=BIRD && preferences[k].niche!=FLOATER)
        return WATCH;
    if (k==FAUNA_SPHEAL && (a.flags&FROST)) return toss<80 ? SKATE : WATCH;
    if (k==FAUNA_CLEFFA && night>=128 && toss<55) return CIRCLE;
    switch (preferences[k].niche) {
    case BIRD:
        if (k==FAUNA_ROWLET && night<96) return WATCH;
        if (k==FAUNA_ZUBAT || k==FAUNA_NOIBAT) return DRIFT;
        return a.flags&OBSTACLE ? (toss<73 ? FLIGHT : WATCH) : DRIFT;
    case FLOATER: return DRIFT;
    case DIGGER: return toss<47 ? BURROW : toss<85 ? FORAGE : WATCH;
    case HOPPER: case AMPHIBIAN: return toss<74 ? BOUNCE : WATCH;
    case CLIMBER:
    default: return toss<53 ? FORAGE : WATCH;
    }
}
#endif
