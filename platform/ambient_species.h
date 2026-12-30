#ifndef WISHES_AMBIENT_SPECIES_H
#define WISHES_AMBIENT_SPECIES_H
#include <stdint.h>

/* Share names with the game without importing its platform headers into SDL. */
#define FIELD_COMPANIONS(X) \
    X(FLETCHLING) X(SWABLU) X(HOPPIP) X(COTTONEE) X(SEWADDLE) X(IGGLYBUFF) \
    X(SENTRET) X(AZURILL) X(SPHEAL) X(SWINUB) X(SMOOCHUM) X(CLEFFA) \
    X(ROWLET) X(TOGEPI) X(PICHU) X(BUDEW) X(TEDDIURSA) X(BONSLY) \
    X(CUTIEFLY) X(WINGULL) X(MARILL) X(MAGBY) X(SANDILE) X(ARON) \
    X(ELEKID) X(JOLTIK) X(NOIBAT) X(MURKROW) X(PIDOVE) X(TYROGUE) \
    X(VULPIX_ALOLA) X(SANDSHREW_ALOLA) X(FOONGUS) X(CHINGLING) X(SNIVY) \
    X(MUNCHLAX) X(HELIOPTILE) X(ROCKRUFF) X(SHINX) X(PSYDUCK) \
    X(HORSEA) X(CHINCHOU) X(FINNEON) X(MANTYKE) X(WOOPER) X(ZUBAT) \
    X(ROGGENROLA) X(DUSKULL) X(PHANTUMP) X(LITWICK)
#define FIELD_KIND(name) FAUNA_##name,
enum field_kind { FIELD_COMPANIONS(FIELD_KIND) FAUNA_COUNT };
#undef FIELD_KIND

/* Texels are palette indices. The renderer never creates a party or wild mon. */
struct field_pose {
    uint8_t texels[32][32];
    uint8_t width, height;
};
struct field_art {
    uint16_t palette[16];
    struct field_pose pose[3][2]; /* front, left and right */
};
const struct field_art *WishesAmbientArt(enum field_kind kind);

enum biome {
    SHELTER, VILLAGE, METROPOLIS, MEADOW, WOODS, GARDEN, SNOWFIELD, PINES,
    FROZEN, SUMMIT, CAVERN, ASH, DUNES, COAST, REEF, BEYOND, SHRINE, TRAINING, SPRING, RUINS,
    BIOME_COUNT
};
enum site_flag { FORBIDDEN=1, OBSTACLE=2, POOL=4, GREEN=8, FROST=16, SAND=32 };
struct field_region {
    unsigned key;
    enum biome biome;
    const void *header;
    int storm;
};
struct field_region WishesRegion(int link);
unsigned WishesSite(const struct field_region *, int, int);
uint64_t WishesResidents(unsigned key, unsigned night);
#endif
