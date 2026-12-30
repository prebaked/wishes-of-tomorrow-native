#ifndef WISHES_AMBIENT_MAP_H
#define WISHES_AMBIENT_MAP_H
#include "constants/region_map_sections.h"
#include "constants/metatile_behaviors.h"
#include "constants/metatile_behaviors_frlg.h"
#include "constants/maps.h"
#include "wild_encounter.h"
#include "metatile_behavior.h"

/* Most maps describe themselves. Some story areas reuse a cave map type
 * for an outdoor counterpart, or omit the map type altogether. */
static enum biome AmbientBiome(const struct MapHeader *m)
{
    if (!m->mapLayout || m->mapLayout->width*m->mapLayout->height<4) return SHELTER;
    switch (m->mapLayoutId) {
    case LAYOUT_SHINKANSEN_INTERIOR: case LAYOUT_SHINKANSEN_INTERIOR_ACT2:
    case LAYOUT_NEW_MAP: case LAYOUT_SHIN_TOKYO_STATION: return SHELTER;
    case LAYOUT_MUNEN_VILLAGE_2: return SNOWFIELD;
    case LAYOUT_MELTING_MILE: return SNOWFIELD;
    case LAYOUT_SHOAL_CAVE_LOW_TIDE_ICE_ROOM: case LAYOUT_MUNEN_LAKE: return FROZEN;
    case LAYOUT_WALNUT_WOODS: case LAYOUT_MEGA_DIMENSION_WALNUT_WOODS: return PINES;
    case LAYOUT_NORTHWIND_CAVERN: return CAVERN;
    case LAYOUT_DOJO: return TRAINING;
    case LAYOUT_TORII: case LAYOUT_DRAGON_KEEPER: return SHRINE;
    case LAYOUT_HOT_SPRING: return SPRING;
    case LAYOUT_ASHLANDS_DESERT: return DUNES;
    case LAYOUT_MEGA_DIMENSION_STAR_SUMMIT: return SUMMIT;
    case LAYOUT_MEGA_DIMENSION_ASHLANDS: return ASH;
    case LAYOUT_MEGA_DIMENSION_NATIONAL_PARK: case LAYOUT_NATIONAL_PARK_ACT2_POSTGAME: return GARDEN;
    case LAYOUT_MEGA_DIMENSION_ROUTE2: case LAYOUT_ROUTE_2: return MEADOW;
    case LAYOUT_MEGA_DIMENSION_SHIN_TOKYO: case LAYOUT_MEGA_DIMENSION_TRADEWIND_TOWN:
    case LAYOUT_SHIN_TOKYO_PC_DREAM: return METROPOLIS;
    }
    if (m->mapType==MAP_TYPE_INDOOR || m->mapType==MAP_TYPE_SECRET_BASE) return SHELTER;
    if (m->mapType==MAP_TYPE_UNDERWATER) return REEF;
    if (m->mapType==MAP_TYPE_OCEAN_ROUTE) return COAST;
    switch (m->regionMapSectionId) {
    case MAPSEC_PETALBURG_WOODS: case MAPSEC_WALNUT_WOODS: return WOODS;
    case MAPSEC_SAFARI_ZONE: case MAPSEC_NATIONAL_PARK: case MAPSEC_CELEBI_ISLAND: return GARDEN;
    case MAPSEC_STAR_SUMMIT: return SUMMIT;
    case MAPSEC_ASHLANDS: case MAPSEC_MT_CHIMNEY: case MAPSEC_FIERY_PATH:
    case MAPSEC_MAGMA_HIDEOUT: return ASH;
    case MAPSEC_DESERT_UNDERPASS: case MAPSEC_DESERT_RUINS: case MAPSEC_MIRAGE_TOWER: return DUNES;
    case MAPSEC_TRADEWIND_TOWN: return METROPOLIS;
    case MAPSEC_NEW_MAUVILLE: case MAPSEC_ABANDONED_SHIP: case MAPSEC_AQUA_HIDEOUT:
        return RUINS;
    case MAPSEC_DISTORTION_WORLD: case MAPSEC_MEGA_DIMENSION: return BEYOND;
    case MAPSEC_SENNEN_LINE: case MAPSEC_MUNEN_VILLAGE: case MAPSEC_FROSTWOOD_TOWN: return VILLAGE;
    }
    switch (m->mapType) {
    case MAP_TYPE_TOWN: return VILLAGE;
    case MAP_TYPE_CITY: return METROPOLIS;
    case MAP_TYPE_UNDERGROUND: return CAVERN;
    default: return m->weather==WEATHER_SANDSTORM ? DUNES : MEADOW;
    }
}

static struct field_region AmbientRegion(const struct MapHeader *m, unsigned key, unsigned weather)
{
    return (struct field_region){key,AmbientBiome(m),m,
        weather==WEATHER_RAIN_THUNDERSTORM || weather==WEATHER_DOWNPOUR || weather==WEATHER_SANDSTORM};
}

static struct field_region ambientLinks[16];

static void AmbientLink(unsigned n,const struct MapConnection *link,const struct MapHeader *m)
{
    if (n<ARRAY_COUNT(ambientLinks))
        ambientLinks[n]=AmbientRegion(m,link->mapGroup*256u+link->mapNum,m->weather);
}

struct field_region WishesRegion(int link)
{
    if ((unsigned)link<ARRAY_COUNT(ambientLinks)) return ambientLinks[link];
    return AmbientRegion(&gMapHeader,(u8)gSaveBlock1Ptr->location.mapGroup*256u+
                         (u8)gSaveBlock1Ptr->location.mapNum,GetCurrentWeather());
}

/* Read only species IDs from the local encounter data. No generation,
 * randomizer, repel, encounter check, or change to the active wild pack. */
static uint64_t ResidentMask(const struct WildPokemonInfo *table,unsigned count)
{
    uint64_t mask=0;
    if (table && table->wildPokemon && table->encounterRate)
        for (unsigned i=0;i<count;++i)
            for (unsigned k=0;k<FAUNA_COUNT;++k)
                if (ambientIds[k]==table->wildPokemon[i].species) mask|=UINT64_C(1)<<k;
    return mask;
}

uint64_t WishesResidents(unsigned key,unsigned night)
{
    for (const struct WildPokemonHeader *h=gWildMonHeaders;h->mapGroup!=MAP_GROUP(MAP_UNDEFINED);++h) {
        if (h->mapGroup*256u+h->mapNum!=key) continue;
        const struct WildEncounterTypes *t=&h->encounterTypes[night>=128 ? TIME_NIGHT : TIME_DAY];
        const struct WildEncounterTypes *base=&h->encounterTypes[TIME_OF_DAY_DEFAULT];
        return ResidentMask(t->landMonsInfo ? t->landMonsInfo : base->landMonsInfo,LAND_WILD_COUNT)
             | ResidentMask(t->waterMonsInfo ? t->waterMonsInfo : base->waterMonsInfo,WATER_WILD_COUNT)
             | ResidentMask(t->fishingMonsInfo ? t->fishingMonsInfo : base->fishingMonsInfo,FISH_WILD_COUNT);
    }
    return 0;
}

unsigned WishesSite(const struct field_region *region,int x,int z)
{
    const struct MapHeader *header=region->header;
    const struct MapLayout *m=header->mapLayout;
    if (!m || !m->map || (unsigned)x>=(unsigned)m->width || (unsigned)z>=(unsigned)m->height)
        return FORBIDDEN;
    const struct MapEvents *ev=header->events;
    if (ev) {
#define AVOID(n,events) for (int i=0;i<ev->n;i++) \
        if (ev->events[i].x==x && ev->events[i].y==z) return FORBIDDEN
        AVOID(warpCount,warps);
        AVOID(coordEventCount,coordEvents);
        AVOID(objectEventCount,objectEvents);
        AVOID(bgEventCount,bgEvents);
#undef AVOID
    }
    u16 raw=m->map[z*m->width+x];
    unsigned id=UNPACK_METATILE(raw);
    if (header==&gMapHeader) {
        if (id!=MapGridGetMetatileIdAt(x+MAP_OFFSET,z+MAP_OFFSET)) return FORBIDDEN;
        for (int i=0;i<OBJECT_EVENTS_COUNT;++i) {
            const struct ObjectEvent *obj=gObjectEvents+i;
            if (obj->active && !obj->invisible && obj->currentCoords.x==x+MAP_OFFSET
                && obj->currentCoords.y==z+MAP_OFFSET) return FORBIDDEN;
        }
    }
    unsigned split=GetNumMetatilesInPrimary(m);
    const struct Tileset *tiles=id<split ? m->primaryTileset : m->secondaryTileset;
    if (!tiles || !tiles->metatileAttributes || raw==MAPGRID_UNDEFINED) return FORBIDDEN;
    if (id>=split) id-=split;
    unsigned attr=m->isFrlg ? ((const u32 *)tiles->metatileAttributes)[id] : tiles->metatileAttributes[id];
    unsigned b=ExtractMetatileAttribute(attr,METATILE_ATTRIBUTE_BEHAVIOR,m->isFrlg);
    if (b>=NUM_METATILE_BEHAVIORS || b==MB_WATERFALL) return FORBIDDEN;
    unsigned site=UNPACK_COLLISION(raw) ? OBSTACLE : 0;
    if (b==(m->isFrlg ? MB_FRLG_ICE : MB_ICE) || b==MB_THIN_ICE || b==MB_CRACKED_ICE)
        site|=FROST;
    else if (MetatileBehavior_IsSurfableWaterOrUnderwater(b) || b==MB_SHALLOW_WATER)
        site|=POOL;
    else if (MetatileBehavior_IsPokeGrass(b) || b==MB_SHORT_GRASS || b==MB_ASHGRASS)
        site|=GREEN;
    else if (b==MB_SAND || b==MB_DEEP_SAND)
        site|=SAND;
    return site;
}
#endif
