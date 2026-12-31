/* Exercise the renderer with synthetic foreground and background planes. */
#include <assert.h>
#include <stdio.h>
#include "../../platform/diorama_actor.c"

uint8_t wishes_layers[H][W], wishes_owner[H][W];
uint16_t wishes_actor[H][W], wishes_original_field[H][W];
uint8_t gWishesPresentedSprite[OWNERS];
int WishesPerchedSprite(void) { return -1; }
void WishesActorFlags(uint8_t *flags) { memset(flags,0,OWNERS); }
uint16_t WishesCharacterColor(unsigned owner,uint16_t c) { (void)owner; return c; }
int WishesBetweenFrames(void) { return 0; }

int main(void)
{
    static float depth[W*H];
    static uint16_t pixels[W*H];
    int group[OWNERS]={0};
    memset(wishes_owner,255,sizeof(wishes_owner));
    struct card c={112,54,127,79,0,0,0,0,0};
    for (int y=54;y<80;++y) {
        float d=diorama_upright_depth(0,y);
        float wx,h,z;
        diorama_unproject(120,y,d,&wx,&h,&z);
        assert(fabsf(z)<0.001f);
        for (int x=112;x<128;++x) {
            wishes_owner[y][x]=0;
            wishes_original_field[y][x]=0x7fff;
            depth[y*W+x]=diorama_upright_depth(y>=72 ? 4 : -4,y);
        }
    }
    wishes_layers[66][120]=254;
    draw_card(0,&c,group,pixels,depth);
    for (int y=54;y<80;++y)
        for (int x=112;x<128;++x)
            assert(!!pixels[y*W+x]==(y<72 && !(x==120 && y==66)));
    puts("Upright occlusion and protected UI passed");
}
