extern unsigned char ios_ram[];
#define IOSBASE ((unsigned long)ios_ram)
extern const unsigned char ios_origin[] __asm("__mh_execute_header");
static inline unsigned long ios_ptr(unsigned int v){
 unsigned long base=(unsigned long)ios_origin;
 unsigned int diff=v-(unsigned int)base;
 return diff<0x12000000u ? base+diff:v;
}
