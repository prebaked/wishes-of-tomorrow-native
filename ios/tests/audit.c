extern void qaInit(void);
extern void exit(int);
static void audit(void) {
    int maps = 0, tables = 0, habitats = 0, actors = 0, art = 0, missing = 0;
    for (int g = 0; g < sizeof(groupSizes) / sizeof(groupSizes[0]); g++)
        for (int n = 0; n < groupSizes[g]; n++) {
            maps++;
            gSaveBlock1Ptr->location.mapGroup = g;
            gSaveBlock1Ptr->location.mapNum = n;
            u16 id = GetCurrentMapWildMonHeaderId();
            if (id == HEADER_NONE)
                continue;
            gMapHeader = *Overworld_GetMapHeaderByGroupAndId(g, n);
            const struct MapLayout *m = gMapHeader.mapLayout;
            if (!m || !m->map)
                continue;
            qaInit();
            for (int a = 0; a <= 1; a++) {
                enum TimeOfDay t = GetTimeOfDayForEncounters(id, a);
                const struct WildEncounterTypes *types = &gWildMonHeaders[id].encounterTypes[t];
                const struct WildPokemonInfo *info = a ? types->waterMonsInfo : types->landMonsInfo;
                if (!info || !info->encounterRate)
                    continue;
                tables++;
                gPlayerAvatar.flags = a ? PLAYER_AVATAR_FLAG_SURFING : PLAYER_AVATAR_FLAG_ON_FOOT;
                habitatArea = a;
                int eligible = 0, px = 0, py = 0;
                for (int y = 7; y < m->height + 7; y++)
                    for (int x = 7; x < m->width + 7; x++) {
                        if (Habitat(x, y)) {
                            eligible++;
                            px = x;
                            py = y;
                        }
                    }
                if (eligible)
                    habitats++;
                visit = -1;
                WishesWildReset();
                for (int y = 7; y < m->height + 7 && !pack[0].active && eligible; y++)
                    for (int x = 7; x < m->width + 7 && !pack[0].active; x++) {
                        if (!Habitat(x, y))
                            continue;
                        WishesWildStep(x, y, TRUE);
                        if (pack[0].active) {
                            px = x;
                            py = y;
                            actors++;
                        }
                    }
                fprintf(stderr, "CHECK %d.%d %d layout=%d tiles=%d spawn=%d at=%d,%d mon=%d shadow=%d\n", g,
                        n, a, gMapHeader.mapLayoutId, eligible, pack[0].active, px - 7, py - 7,
                        pack[0].active ? GetMonData(&pack[0].mon, MON_DATA_SPECIES) : 0,
                        pack[0].active ? GetMonData(&pack[0].mon, MON_DATA_IS_SHADOW) : 0);
                for (int k = 0; k < (a ? WATER_WILD_COUNT : LAND_WILD_COUNT); k++) {
                    int spec = info->wildPokemon[k].species;
                    if (!spec)
                        continue;
                    CreateWildMon(spec, info->wildPokemon[k].minLevel);
                    pack[0].mon = gEnemyParty[0];
                    art++;
                    if (!LoadWildArt(&pack[0])) {
                        missing++;
                        fprintf(stderr, "BADART %d\n", spec);
                    }
                }
            }
        }
    fprintf(stderr, "RESULT maps=%d tables=%d habitats=%d actors=%d art=%d missing=%d\n", maps, tables,
            habitats, actors, art, missing);
    exit(!!missing || actors != habitats);
}
