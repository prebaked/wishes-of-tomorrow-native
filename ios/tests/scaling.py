"""Compile and check the presentation filter from the patched game."""
from pathlib import Path
import subprocess
import tempfile

source = Path('game/platform/video.c').read_text()
start = source.index('static inline int color_distance(')
end = source.index('static int display_field(',start)
test = r'''
#include <assert.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
uint8_t wishes_layers[160][240];
''' + source[start:end] + r'''
int main(void)
{
    static uint16_t src[240*160], copy[240*160];
    static uint32_t dst[480*320];
    int p=80*240+120, q=160*480+240;
    src[p-1]=src[p-240]=0x7fff;
    src[p+5]=31;
    memcpy(copy,src,sizeof(src));
    enlarge_field(src,dst);
    assert(!memcmp(copy,src,sizeof(src)));
    assert(dst[q]!=field_rgb(0) && dst[q]!=field_rgb(0x7fff));
    assert(dst[q+481]==field_rgb(0));
    assert(dst[q+10]==0xffff0000u && dst[q+11]==0xffff0000u);
    assert(field_rgb(0x7c00)==0xff0000ffu && field_rgb(0x03e0)==0xff00ff00u);
    uint32_t weak=dst[q];
    src[p-241]=0x7fff;
    enlarge_field(src,dst);
    assert(dst[q]>weak && dst[q]<field_rgb(0x7fff));
    wishes_layers[79][119]=254;
    enlarge_field(src,dst);
    assert(dst[q]==field_rgb(0));
    wishes_layers[79][119]=0;
    wishes_layers[80][120]=254;
    enlarge_field(src,dst);
    assert(dst[q]==field_rgb(0));
    for (int i=0;i<240*160;i++) src[i]=0x3def;
    enlarge_field(src,dst);
    for (int i=0;i<480*320;i++) assert(dst[i]==field_rgb(0x3def));
}
'''
with tempfile.TemporaryDirectory() as folder:
    exe=Path(folder)/'scale'
    subprocess.run(['clang','-x','c','-','-O1','-Wall','-Wextra','-Werror',
                    '-fsanitize=address,undefined','-o',exe],input=test,text=True,check=True)
    subprocess.run([exe],check=True)
print('Corner, color, isolated point, text, uniform fill and source checks passed')
