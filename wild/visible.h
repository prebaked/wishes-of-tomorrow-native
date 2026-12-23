// Included by wild_encounter.c to share its encounter rules without exporting internals.
#include "decompress.h"
#include "field_screen_effect.h"
#include "field_control_avatar.h"
#include "event_object_movement.h"
#include "palette.h"
#include "constants/event_object_movement.h"
#include "platform/font.h"
#include <stdio.h>
extern char *getenv(const char *);

enum { WILD_SLOTS = 6, STRIDE = 16 };
struct FieldWild
{
    struct Pokemon mon;
    int x, y, dx, dy, travel, delay, facing, behavior;
    int width, frames, bottom;
    const union AnimCmd *const *anims;
    bool8 active, shiny;
    const u16 *palette;
    u32 sheet[6144];
};

static struct FieldWild pack[WILD_SLOTS];
static bool8 classic, configured, replacing, tracing;
static u32 tick, nextSpawn, notice;
static rng_value_t motion;
static const struct WildPokemonInfo *land;
static u32 leader;
static bool8 randomized;
#define WLOG(...) do { if (tracing) fprintf(stderr, __VA_ARGS__); } while(0)

void WishesWildReset(void)
{
    for (int i=0; i<WILD_SLOTS; i++) pack[i].active = FALSE;
    land = NULL;
    replacing = FALSE;
    nextSpawn = 0;
}

static void ConfigureGrass(void)
{
    if (configured) return;
    configured = TRUE;
    const char *mode = getenv("WISHES_CLASSIC");
    classic = mode && !strcmp(mode,"1");
    tracing = getenv("WISHES_WILD_TRACE") != NULL;
}

void WishesWildToggle(void)
{
    ConfigureGrass();
    classic = !classic;
    notice = 100;
    WishesWildReset();
    fprintf(stderr, "Field encounters: %s\n",classic ? "classic" : "visible");
}

static bool8 WishesWildReplacesSteps(void)
{
    return replacing && !classic && gMapHeader.mapLayoutId == LAYOUT_MELTING_MILE;
}

static int Distance(int x, int y, int px, int py)
{
    return abs(x-px)+abs(y-py);
}

static bool8 Habitat(int x, int y)
{
    const struct MapEvents *events = gMapHeader.events;
    if (events) {
        for (int i=0;i<events->coordEventCount;i++)
            if (events->coordEvents[i].x==x-MAP_OFFSET && events->coordEvents[i].y==y-MAP_OFFSET) return FALSE;
        for (int i=0;i<events->warpCount;i++)
            if (events->warps[i].x==x-MAP_OFFSET && events->warps[i].y==y-MAP_OFFSET) return FALSE;
    }
    return (unsigned)(x-MAP_OFFSET)<gMapHeader.mapLayout->width
        && (unsigned)(y-MAP_OFFSET)<gMapHeader.mapLayout->height
        && !MapGridGetCollisionAt(x,y)
        && MetatileBehavior_IsLandWildEncounter(MapGridGetMetatileBehaviorAt(x,y));
}

static bool8 Vacant(int x, int y)
{
    if (!Habitat(x,y) || GetObjectEventIdByXY(x,y) != OBJECT_EVENTS_COUNT) return FALSE;
    for (int i=0; i<WILD_SLOTS; i++) {
        struct FieldWild *a = &pack[i];
        if (a->active && ((a->x==x && a->y==y) || (a->x+a->dx==x && a->y+a->dy==y))) return FALSE;
    }
    return TRUE;
}

static int Texel(const struct FieldWild *a, int frame, int x, int y)
{
    int w = a->width;
    int tile = (y>>3)*(w>>3)+(x>>3);
    int byte = frame*w*w/2+tile*32+(y&7)*4+(x>>1);
    return (((const u8 *)a->sheet)[byte] >> (4*(x&1))) & 15;
}

static bool8 LoadWildArt(struct FieldWild *a)
{
    u16 species = GetMonData(&a->mon, MON_DATA_SPECIES);
    if (!species || species >= NUM_SPECIES) return FALSE;
    bool8 female = GetMonGender(&a->mon)==MON_FEMALE;
    a->shiny = IsMonShiny(&a->mon);
    const struct SpeciesInfo *info = &gSpeciesInfo[species];
    const struct ObjectEventGraphicsInfo *art = &info->overworldData;
    a->palette = a->shiny ? info->overworldShinyPalette : info->overworldPalette;
#if P_GENDER_DIFFERENCES
    if (female && info->overworldDataFemale.images) {
        art = &info->overworldDataFemale;
        const u16 *pal = a->shiny ? info->overworldShinyPaletteFemale : info->overworldPaletteFemale;
        if (pal) a->palette = pal;
    }
#endif
    if (!a->palette) a->palette = GetMonSpritePalFromSpecies(species,a->shiny,female);
    if (!a->palette || !art->anims || !art->images || !art->images->data || !art->compressed
        || (art->width!=32 && art->width!=64) || art->width!=art->height) return FALSE;
    const u32 *src = (const u32 *)art->images->data;
    u32 size = GetDecompressedDataSize(src);
    a->anims = art->anims;
    a->width = art->width;
    a->frames = size/(art->width*art->width/2);
    if (size>sizeof(a->sheet) || !a->frames) return FALSE;
    DecompressDataWithHeaderWram(src,a->sheet);
    for (a->bottom=a->width-1; a->bottom>=0; a->bottom--)
        for (int x=0; x<a->width; x++)
            if (Texel(a,0,x,a->bottom)) return TRUE;
    return FALSE;
}

static void WildIdentity(const char *event, int id, struct Pokemon *mon)
{
    if (!tracing) return;
    u32 hash=2166136261u;
    for (unsigned i=0;i<sizeof(*mon);i++) hash=(hash^((u8 *)mon)[i])*16777619u;
    WLOG("wild %s t=%u id=%d species=%u lvl=%u shiny=%d pid=%u hash=%08x random=%d\n",
         event,tick,id,GetMonData(mon,MON_DATA_SPECIES),GetMonData(mon,MON_DATA_LEVEL),
         IsMonShiny(mon),GetMonData(mon,MON_DATA_PERSONALITY),hash,randomized);
}

static bool8 RollActor(struct FieldWild *a)
{
    // The engine generator owns gEnemyParty. Keep pending scripted opponents intact.
    struct Pokemon held[PARTY_SIZE];
    memcpy(held,gEnemyParty,sizeof(held));
    u8 count=gEnemyPartyCount;
    bool8 ok = TryGenerateWildMon(land,WILD_AREA_LAND,WILD_CHECK_REPEL|WILD_CHECK_KEEN_EYE);
    if (ok) a->mon=gEnemyParty[0];
    memcpy(gEnemyParty,held,sizeof(held));
    gEnemyPartyCount=count;
    return ok && LoadWildArt(a);
}

static void SpawnActor(int id, int px, int py)
{
    int x=0,y=0, candidates=0;
    for (int j=py-4;j<=py+4;j++)
        for (int i=px-7;i<=px+7;i++) {
            if (Distance(i,j,px,py)<3 || !Vacant(i,j)) continue;
            bool8 room=TRUE;
            for (int k=0;k<WILD_SLOTS;k++)
                if (pack[k].active && Distance(i,j,pack[k].x,pack[k].y)<2) room=FALSE;
            if (room && LocalRandom(&motion)%++candidates==0) { x=i; y=j; }
        }
    struct FieldWild *a=&pack[id];
    if (!candidates || !RollActor(a)) return;
    a->active=TRUE;
    a->x=x; a->y=y; a->dx=a->dy=a->travel=0;
    a->delay=20+LocalRandom(&motion)%64;
    a->behavior=LocalRandom(&motion)%3;
    a->facing=0;
    WildIdentity("spawn",id,&a->mon);
    WLOG("wild at id=%d tile=%d,%d style=%d size=%d frames=%d\n",id,x-MAP_OFFSET,y-MAP_OFFSET,a->behavior,a->width,a->frames);
}

static void Roam(struct FieldWild *a, int px, int py)
{
    if (a->travel) {
        if (--a->travel==0) {
            a->x+=a->dx; a->y+=a->dy;
            a->dx=a->dy=0;
        }
        return;
    }
    if (a->delay>0) { a->delay--; return; }
    a->delay=24+LocalRandom(&motion)%66;
    int dist=Distance(a->x,a->y,px,py);
    if (dist<=1) return; // leave an adjacent actor available for contact
    int bias=dist<=5 ? (a->behavior==1 ? -1 : a->behavior==2 ? 1 : 0) : 0;
    int best=-999;
    static const int delta[4][2]={{0,1},{0,-1},{-1,0},{1,0}};
    for (int i=0;i<4;i++) {
        int x=a->x+delta[i][0], y=a->y+delta[i][1];
        if (!Vacant(x,y) || (x==px && y==py)
            || MapGridGetElevationAt(x,y)!=MapGridGetElevationAt(a->x,a->y)) continue;
        int score=bias*Distance(x,y,px,py)*16+(LocalRandom(&motion)&15);
        if (score>best) { best=score; a->facing=i; }
    }
    if (best==-999) return;
    a->dx=delta[a->facing][0]; a->dy=delta[a->facing][1];
    a->travel=STRIDE;
    WLOG("wild move t=%u id=%d from=%d,%d to=%d,%d bias=%d dist=%d\n",tick,(int)(a-pack),a->x-MAP_OFFSET,a->y-MAP_OFFSET,a->x+a->dx-MAP_OFFSET,a->y+a->dy-MAP_OFFSET,bias,dist);
}

static bool8 WildContact(int id)
{
    struct Pokemon first=pack[id].mon;
    bool8 pair=TryDoDoubleWildBattle() && TryGenerateWildMon(land,WILD_AREA_LAND,WILD_CHECK_KEEN_EYE);
    if (pair) gEnemyParty[1]=gEnemyParty[0];
    else ZeroEnemyPartyMons();
    gEnemyParty[0]=first;
    WildIdentity("battle",id,&gEnemyParty[0]);
    WishesWildReset();
    RestartWildEncounterImmunitySteps();
    if (pair) BattleSetup_StartDoubleWildBattle();
    else BattleSetup_StartWildBattle();
    return TRUE;
}

bool8 WishesWildStep(s16 px, s16 py, bool8 stepped)
{
    ConfigureGrass();
    if (classic || gMapHeader.mapLayoutId!=LAYOUT_MELTING_MILE || sWildEncountersDisabled
        || gPaletteFade.active || GetSafariZoneFlag() || FollowerNPCIsBattlePartner()) {
        if (land) WishesWildReset();
        return FALSE;
    }
    // No synthetic party or story progression in the shipping preview.
    bool8 ready=FALSE;
    for (int k=0;k<gPlayerPartyCount;k++)
        if (GetMonData(&gPlayerParty[k],MON_DATA_HP) && !GetMonData(&gPlayerParty[k],MON_DATA_IS_EGG)) { ready=TRUE; break; }
    u32 header=GetCurrentMapWildMonHeaderId();
    if (!ready || header==HEADER_NONE) { WishesWildReset(); return FALSE; }
    enum TimeOfDay when=GetTimeOfDayForEncounters(header,WILD_AREA_LAND);
    const struct WildPokemonInfo *table=gWildMonHeaders[header].encounterTypes[when].landMonsInfo;
    if (!table || !table->encounterRate) { WishesWildReset(); return FALSE; }
    bool8 randMode=WotRandomizerOption(FLAG_WOT_RAND_WILD);
    u32 pid=GetMonData(&gPlayerParty[0],MON_DATA_PERSONALITY);
    if (table!=land || pid!=leader || randMode!=randomized) {
        WishesWildReset();
        land=table; leader=pid; randomized=randMode;
        motion=LocalRandomSeed(Random32());
        WLOG("wild enter player=%d,%d time=%d\n",px-MAP_OFFSET,py-MAP_OFFSET,when);
    }
    tick++;
    replacing=TRUE;
    int vacant=-1;
    for (int i=0;i<WILD_SLOTS;i++) {
        struct FieldWild *a=&pack[i];
        if (a->active && (abs(a->x-px)>10 || abs(a->y-py)>7 || !Habitat(a->x,a->y)
            || !IsWildLevelAllowedByRepel(GetMonData(&a->mon,MON_DATA_LEVEL)))) a->active=FALSE;
        if (a->active) {
            // A moving NPC always owns its destination, even after a spawn.
            u8 here=GetObjectEventIdByXY(a->x,a->y);
            u8 there=GetObjectEventIdByXY(a->x+a->dx,a->y+a->dy);
            if ((here<OBJECT_EVENTS_COUNT && here!=gPlayerAvatar.objectEventId)
             || (there<OBJECT_EVENTS_COUNT && there!=gPlayerAvatar.objectEventId)) a->active=FALSE;
        }
        if (!a->active) { if (vacant<0) vacant=i; continue; }
        if ((a->x==px && a->y==py) || (a->x+a->dx==px && a->y+a->dy==py)) {
            if (stepped || IsPlayerStandingStill()) return WildContact(i);
            continue;
        }
        Roam(a,px,py);
    }
    if (vacant>=0 && tick>=nextSpawn) {
        SpawnActor(vacant,px,py);
        nextSpawn=tick+8;
    }
    if (stepped) WLOG("wild player t=%u tile=%d,%d\n",tick,px-MAP_OFFSET,py-MAP_OFFSET);
    return FALSE;
}

extern u8 wishes_layers[160][240];
extern u8 wishes_owner[160][240];
extern int WishesWildProject(int,int,int *,int *);
extern int WishesWildExposed(int,int);
static bool8 VisiblePixel(int x,int y,int feet,int cx,int cy,const s16 *depth,int w,int h)
{
    if ((unsigned)x>=240 || (unsigned)y>=160 || wishes_layers[y][x]==254 ) return FALSE;
    if (w==-1) return WishesWildExposed(x,y);
    if (wishes_owner[y][x]<128) return FALSE;
    int u=x+cx-120, v=y+cy-80;
    return !depth || ((unsigned)u<(unsigned)w && (unsigned)v<(unsigned)h && depth[v*w+u]<=feet+1);
}

static void DrawWild(struct FieldWild *a,u16 *pixels,int cx,int cy,const s16 *depth,int w,int h)
{
    int travel=STRIDE-a->travel;
    int x=(a->x-MAP_OFFSET)*16+8+a->dx*travel;
    int z=(a->y-MAP_OFFSET)*16+14+a->dy*travel;
    int sx=x-cx+120, sy=z-cy+80;
    int scale=w==-1 ? WishesWildProject(x,z,&sx,&sy) : 256;
    if (sx<-32 || sx>=272 || sy<0 || sy>=211) return;
    const union AnimCmd *walk=a->anims[ANIM_STD_GO_SOUTH+a->facing];
    const union AnimCmd *idle=a->anims[ANIM_STD_FACE_SOUTH+a->facing];
    int phase=(tick+13*(a-pack))%96;
    int bob=a->travel ? ((a->travel&7)>=4) : (phase<11);
    const union AnimCmd *pose=idle;
    if (walk && (a->travel || bob)) {
        pose=walk;
        if (bob && walk[0].type>=0 && walk[1].type>=0) pose++;
    }
    int frame=pose && pose->type>=0 && pose->type<a->frames ? pose->type : 0;
    bool8 mirror=pose && pose->frame.hFlip;
    // Bend a few existing grass pixels aside during each stride.
    if (a->travel) {
        int sway=(a->travel&4) ? 1 : -1;
        for (int j=0;j<5;j++) for (int i=-7;i<7;i++) {
            int px=sx-i*sway,py=sy-j;
            if (VisiblePixel(px,py,z,cx,cy,depth,w,h) && VisiblePixel(px-sway,py,z,cx,cy,depth,w,h))
                pixels[py*240+px]=pixels[py*240+px-sway];
        }
    }
    for (int j=-2;j<=0;j++) for (int i=-7;i<=7;i++) {
        if (i*i+10*(j+1)*(j+1)>42 || !VisiblePixel(sx+i,sy+j,z,cx,cy,depth,w,h)) continue;
        u16 *c=&pixels[(sy+j)*240+sx+i];
        *c-=(*c&0x739c)>>2;
    }
    // Foot-anchored cutout. Leave the source grass tips in front of the lower body.
    int size=((a->width==64 ? 40 : a->width)*scale+128)/256;
    for (int j=0;j<size;j++) {
        int iy=a->bottom-j*a->width/size, py=sy-j-bob;
        if (iy<0) break;
        for(int i=0;i<size;i++) {
            int px=sx-size/2+i;
            if (j+bob<3+(((x+i)*13+(a->travel>>2))&3)) continue;
            int ix=i*a->width/size;
            int index=Texel(a,frame,mirror ? a->width-1-ix : ix,iy);
            if (index && VisiblePixel(px,py,z,cx,cy,depth,w,h)) pixels[py*240+px]=a->palette[index];
        }
    }
    if (a->shiny) {
        for (int k=0;k<2;k++) {
            int age=(phase+24*k)%48;
            if (age>=24) continue;
            int tx=sx+(k?10:-10), ty=sy-16-age/3;
            int r=1+(age<12 ? age : 23-age)/4;
            for(int i=-r;i<=r;i++) for(int j=-r;j<=r;j++) {
                if (i && j) continue;
                if (VisiblePixel(tx+i,ty+j,z,cx,cy,depth,w,h))
                    pixels[(ty+j)*240+tx+i]=abs(i)+abs(j)<=1 ? 0x7fff : 0x039f;
            }
        }
    }
}

static void DrawWildPack(u16 *pixels,int cx,int cy,const s16 *depth,int w,int h)
{
    struct FieldWild *order[WILD_SLOTS];
    int n=0;
    for(int i=0;i<WILD_SLOTS;i++) if(pack[i].active) {
        int j=n++;
        while(j && order[j-1]->y>pack[i].y) {order[j]=order[j-1];j--;}
        order[j]=&pack[i];
    }
    for(int i=0;i<n;i++) DrawWild(order[i],pixels,cx,cy,depth,w,h);
}

void WishesWildDraw(u16 *pixels,int cx,int cy,const s16 *depth,int w,int h)
{
    if (ArePlayerFieldControlsLocked() || gPaletteFade.active) return;
    if (WishesWildReplacesSteps()) DrawWildPack(pixels,cx,cy,depth,w,h);
    if (notice) {
        const char *label=classic ? "Classic encounters" : "Visible encounters";
        int len=(int)strlen(label);
        for(int y=0;y<16;y++) for(int x=0;x<len*6+12;x++) {
            int u=x-6,v=y-4;
            bool8 ink=u>=0 && u<len*6 && (u%6)<5 && (unsigned)v<8
                && (font_glyph_row(label[u/6],v) & (16>>(u%6)));
            pixels[(y+138)*240+x+6]=ink?0x7fff:(x<3?0x37f0:0x28e6);
        }
        notice--;
    }
}
