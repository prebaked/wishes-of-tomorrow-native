#include "battle.h"
#include "main.h"
#include "task.h"
extern const u16 *frame_pixels(void);
int qaDraw;
static int frames;
static int dxq[] = {0, 0, 0, -1, 1}, dyq[] = {0, 1, -1, 0, 0}, keys[] = {0, 128, 64, 32, 16};
static int nav(int x, int y, int tx, int ty) {
    static int queue[65536], seen[65536];
    memset(seen, 0, sizeof(seen));
    int w = gMapHeader.mapLayout->width, h = gMapHeader.mapLayout->height;
    if (w > 256 || h > 256 || (unsigned)x >= w || (unsigned)y >= h)
        return 0;
    int s = 256 * y + x, goal = ty * 256 + tx;
    queue[0] = s;
    seen[s] = -1;
    int head = 0, end = 1;
    while (head < end) {
        int p = queue[head++];
        for (int d = 1; d <= 4; d++) {
            int u = p % 256 + dxq[d], v = p / 256 + dyq[d], k = v * 256 + u;
            if ((unsigned)u >= w || (unsigned)v >= h || seen[k])
                continue;
            if (MapGridGetCollisionAt(u + 7, v + 7) ||
                MetatileBehavior_IsSurfableWaterOrUnderwater(MapGridGetMetatileBehaviorAt(u + 7, v + 7)))
                continue;
            int obj = GetObjectEventIdByXY(u + 7, v + 7);
            if (obj < OBJECT_EVENTS_COUNT && obj != gPlayerAvatar.objectEventId)
                continue;
            if (pack[0].active && k != goal &&
                ((pack[0].x == u + 7 && pack[0].y == v + 7) ||
                 (pack[0].x + pack[0].dx == u + 7 && pack[0].y + pack[0].dy == v + 7)))
                continue;
            if (k != goal) {
                int warp = 0;
                for (int z = 0; z < gMapHeader.events->warpCount; z++)
                    if (gMapHeader.events->warps[z].x == u && gMapHeader.events->warps[z].y == v)
                        warp = 1;
                if (warp)
                    continue;
            }
            seen[k] = p == s ? d : seen[p];
            if (k == goal)
                return seen[k];
            queue[end++] = k;
        }
    }
    return 0;
}
static int ready(void) {
    return gMain.callback2 == CB2_Overworld && !gPaletteFade.active && !ArePlayerFieldControlsLocked() &&
           !gMain.inBattle;
}
#include "constants/moves.h"
#include "item.h"
#include "script_pokemon_util.h"
static void train(int level) {
    if (!ready() || !gPlayerPartyCount)
        exit(50);
    struct Pokemon *p = gPlayerParty;
    u16 spec = GetMonData(p, MON_DATA_SPECIES);
    u32 xp = gExperienceTables[gSpeciesInfo[spec].growthRate][level];
    SetMonData(p, MON_DATA_EXP, &xp);
    SetMonData(p, MON_DATA_LEVEL, &level);
    CalculateMonStats(p);
    SetMonMoveSlot(p, MOVE_OBLIVION_WING, 0);
    SetMonMoveSlot(p, MOVE_EARTHQUAKE, 1);
    SetMonMoveSlot(p, MOVE_DRAGON_CLAW, 2);
    SetMonMoveSlot(p, MOVE_IRON_HEAD, 3);
    HealPlayerParty();
    fprintf(stderr, "QA TRAIN level=%d species=%d\n", level, spec);
}
static void report(int x, int y) {
    FILE *img = fopen("frame.bin", "wb");
    fwrite(frame_pixels(), 2, 240 * 160, img);
    fclose(img);
    fprintf(stderr,
            "QA %d map=%d.%d xy=%d,%d ready=%d battle=%d count=%d hp=%d clear=%d cb=%lx tasks=", frames,
            gSaveBlock1Ptr->location.mapGroup, gSaveBlock1Ptr->location.mapNum, x, y, ready(), gMain.inBattle,
            gPlayerPartyCount, GetMonData(gPlayerParty, MON_DATA_HP), FlagGet(FLAG_SYS_GAME_CLEAR),
            (unsigned long)gMain.callback2 - (unsigned long)ios_origin);
    for (int i = 0; i < 16; i++)
        if (gTasks[i].isActive)
            fprintf(stderr, "%lx,", (unsigned long)gTasks[i].func - (unsigned long)ios_origin);
    fprintf(stderr, " badges=");
    for (int i = 0; i < 8; i++)
        fprintf(stderr, "%d", FlagGet(FLAG_BADGE01_GET + i));
    fprintf(stderr, " story=");
    int checks[] = {FLAG_STARSUMMIT_INTRO_SEEN,     FLAG_ACT2_MET_CLARKSON_DISTORTION,
                    FLAG_ACT2_CROSSED_TO_MUNEN,     FLAG_ACT2_LAB_DRACO_FLED,
                    FLAG_ACT2_RESEARCH_RESOLVED,    FLAG_ACT2_HOME_CUTSCENE_DONE,
                    FLAG_ACT2_SAFEHOUSE_INTRO_DONE, FLAG_ACT3_STARTED,
                    FLAG_ACT3_ARRIVED_SHIN_TOKYO,   FLAG_ACT3_INSPECTION_DONE,
                    FLAG_ACT3_MINISTER_CALLED,      FLAG_ACT3_MIKMANC_FREED,
                    FLAG_ACT3_ARREST_DONE,          FLAG_WOT_ONI_DEFEATED,
                    FLAG_WOT_TOWER_JIRACHI_GONE};
    for (int i = 0; i < 15; i++)
        fprintf(stderr, "%d", FlagGet(checks[i]));
    fprintf(stderr, "\n");
    if (!ready())
        return;
    FILE *f = fopen("field", "w");
    for (int v = 0; v < gMapHeader.mapLayout->height; v++) {
        for (int u = 0; u < gMapHeader.mapLayout->width; u++) {
            int b = MapGridGetMetatileBehaviorAt(u + 7, v + 7);
            int ch = MapGridGetCollisionAt(u + 7, v + 7)               ? '#'
                     : MetatileBehavior_IsSurfableWaterOrUnderwater(b) ? '~'
                     : MetatileBehavior_IsLandWildEncounter(b)         ? ','
                                                                       : '.';
            for (int i = 0; i < gMapHeader.events->warpCount; i++)
                if (gMapHeader.events->warps[i].x == u && gMapHeader.events->warps[i].y == v)
                    ch = 'W';
            for (int i = 0; i < gMapHeader.events->coordEventCount; i++)
                if (gMapHeader.events->coordEvents[i].x == u && gMapHeader.events->coordEvents[i].y == v)
                    ch = '+';
            int id = GetObjectEventIdByXY(u + 7, v + 7);
            if (id < OBJECT_EVENTS_COUNT)
                ch = 'A' + id;
            if (pack[0].active && pack[0].x == u + 7 && pack[0].y == v + 7)
                ch = '*';
            fputc(x == u && y == v ? '@' : ch, f);
        }
        fputc(10, f);
    }
    fclose(f);
}
u16 qaKeys(u16 k) {
    static int init, mode, a, b, c, left, age, settle, prev;
    static FILE *in;
    frames++;
    if (!init) {
        if (!ready())
            return k;
        if (getenv("AUDIT") && gPlayerPartyCount)
            audit();
        if (!getenv("STORY") || frames < 500)
            return k;
        in = fopen("route", "r");
        if (!in)
            exit(44);
        init = 1;
    }
    s16 x = 0, y = 0;
    if (gMain.callback2 == CB2_Overworld) {
        PlayerGetDestCoords(&x, &y);
        x -= 7;
        y -= 7;
    }
    if (prev != gMain.inBattle) {
        prev = gMain.inBattle;
        fprintf(stderr, "QA battle=%d f=%d type=%x outcome=%d\n", prev, frames, gBattleTypeFlags,
                gBattleOutcome);
    }
    if (left > 0 && !settle) {
        left--;
        age++;
        if (mode == 1)
            return a;
        if (mode == 2)
            return age % b == 1 ? a : 0;
        if (mode == 3 && (!ready() || age < a))
            return age % 6 == 1 ? b : 0;
        if (mode == 4 && ready() && (x != a || y != b)) {
            int d = nav(x, y, a, b);
            if (d)
                return keys[d];
            if (age < 25)
                return 0;
            fprintf(stderr, "NO PATH to %d,%d\n", a, b);
        }
        if (mode == 5 && ready() && gSaveBlock1Ptr->location.mapNum == b)
            return a;
        if (mode == 6 && !gMain.inBattle)
            return age % 6 == 1 ? a : 0;
        if (mode == 7 && gMain.inBattle)
            return age % 6 == 1 ? a : 0;
    }
    if (!settle) {
        settle = 1;
        qaDraw = 1;
        return 0;
    }
    if (settle == 1) {
        settle = 2;
        return 0;
    }
    report(x, y);
    qaDraw = settle = 0;
    char buf[160];
    if (!fgets(buf, sizeof buf, in))
        exit(43);
    fprintf(stderr, "DO %s", buf);
    if (sscanf(buf, "%d %d %d %d", &mode, &a, &b, &c) != 4)
        exit(47);
    age = 0;
    left = c;
    if (mode == 0)
        exit(0);
    if (mode == 8)
        train(a);
    if (mode == 11) {
        u16 spec = SPECIES_DIALGA;
        u8 ev = 252;
        SetMonData(gPlayerParty, MON_DATA_SPECIES, &spec);
        SetMonData(gPlayerParty, MON_DATA_SPATK_EV, &ev);
        SetMonData(gPlayerParty, MON_DATA_ATK_EV, &ev);
        train(100);
        SetMonMoveSlot(gPlayerParty, MOVE_DRAGON_CLAW, 0);
        SetMonMoveSlot(gPlayerParty, MOVE_OBLIVION_WING, 2);
        HealPlayerParty();
    }
    if (mode == 12) {
        SetMonMoveSlot(gPlayerParty, a, 0);
        HealPlayerParty();
    }
    if (mode == 9)
        HealPlayerParty();
    if (mode == 10)
        AddBagItem(ITEM_MASTER_BALL, a);
    return 0;
}
