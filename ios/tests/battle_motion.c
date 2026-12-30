/* Isolated sprite memory. Compile against the patched iOS game. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
static uint16_t memory[512];
#define IOSBASE ((uintptr_t)memory - 0x7000000u)
#include "ppu_obj.c"

uint8_t gWishesPresentedSprite[OAM_OBJ_COUNT];

static unsigned capture(int continuous)
{
    uint16_t before[512];
    memcpy(before, memory, sizeof before);
    unsigned phases = ppu_battle_objects(continuous);
    assert(!memcmp(before, memory, sizeof before));
    return phases;
}

int main(void)
{
    for (unsigned i=1; i<OAM_OBJ_COUNT; ++i)
        memory[4*i]=ATTR0_DISABLE;
    memory[0]=36;
    memory[1]=70;
    assert(!capture(0));
    memory[1]=74;
    assert(capture(1)==1);
    assert(sample[0][0].sprite.x==72);
    memory[1]=71;
    assert(capture(1)==2);
    assert(sample[0][0].sprite.x==73 && sample[1][0].sprite.x==72);

    /* A different actor can inherit an entry with identical tile indices. */
    ++gWishesPresentedSprite[0];
    memory[1]=75;
    assert(!capture(1) && sample[0][0].sprite.x==75);
    memory[1]=150;
    assert(!capture(1));
    memory[1]=151;
    memory[2]=20;
    assert(!capture(1));
    memory[1]=153;
    assert(!capture(0));
    memory[0]|=ATTR0_AFFINE;
    memory[3]=memory[15]=256;
    assert(!capture(1));
    memory[3]=320;
    assert(capture(1)==1 && sample[0][0].sprite.pa==288);
    puts("Battle motion checks passed");
}
