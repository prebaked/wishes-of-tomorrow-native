#ifndef WISHES_ATMOSPHERE_H
#define WISHES_ATMOSPHERE_H

/* Read-only snapshot from the field engine. No clock or RNG calls. */
enum air_kind {
    AIR_STILL, AIR_CLEAR, AIR_SNOW, AIR_RAIN, AIR_LEAVES,
    AIR_EMBERS, AIR_DUST, AIR_MIST
};

struct field_atmosphere {
    enum air_kind air;
    unsigned night; /* 0 at noon, 256 at night */
    int village;
};

#endif
