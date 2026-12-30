#ifndef WISHES_FIELD_WILDLIFE_H
#define WISHES_FIELD_WILDLIFE_H

/* Tiny original scenery sprites. These have no object event, hit box,
 * save data, encounter slot or random state. Draw before the actor pass. */
enum visitor_kind { FINCH, MOTH, SKIPPER };
struct visitor { int map, x, z, height; enum visitor_kind kind; unsigned phase; };

static void draw_visitor(uint16_t *pixels, const struct visitor *v, unsigned tick, unsigned night)
{
    static const char *const art[][8]={
        {"   ## #  ","  #bb#b# "," ##babb# ","#bbba#ao "," ##bwaa# "," #gbbw#  ","  ####   ","   o o   "},
        {"##     ##","#a#   #a#","#gw# #wg#"," #ab#ba# ","  #wow#  "," #ag#ga# ","  ## ##  ","         "},
        {"  #   #  "," #g# #g# "," #ggggg# ","#gw#g#wg#","#gaaaaag#"," #waoaw# ","  #www#  "," #g# #g# "}
    };
    unsigned beat=tick+v->phase;
    float dx=(float)(v->x-camera_x), dz=(float)(v->z-camera_z);
    if (fabsf(dx)>168 || fabsf(dz)>135) return;
    float wave=sinf((float)(beat%240u)*0.02617994f);
    float lift=0;
    if (v->kind==MOTH) {
        dx+=wave*10.0f;
        lift=5.0f+3.0f*sinf((float)(beat%120u)*0.05235988f);
    } else if (beat%210u<24u) {
        lift=4.0f*sinf((float)(beat%210u)*0.13089969f);
    }
    struct diorama_point foot=diorama_project(dx,(float)v->height,dz);
    struct diorama_point point=diorama_project(dx,(float)v->height+lift,dz);
    int x=(int)floorf(point.x), y=(int)floorf(point.y);
    if (x< -5 || x>=W+5 || y<0 || y>=H+10) return;
    int base=(int)floorf(foot.y);
    for (int i=-3;i<=3;i++)
        speck(pixels,(int)foot.x+i,base,foot.d-2,0x20a5,(unsigned)(10-abs(i)*2));
    if (v->kind==MOTH && night)
        field_glow(pixels,x,y-4,9,point.d-3,0x27bf,night/32u);
    for (int j=0;j<8;j++) for (int i=0;i<9;i++) {
        char ink=art[v->kind][j][i];
        if (ink==' ') continue;
        uint16_t c=0x1843;
        switch (ink) {
            case 'a': c=0x2eff; break;
            case 'b': c=0x6da8; break;
            case 'g': c=0x3a6a; break;
            case 'o': c=0x119f; break;
            case 'w': c=0x73ff; break;
        }
        int u=i-4;
        if (v->kind==MOTH && (beat/9u)%2u) u/=2;
        if (v->kind==FINCH && (beat/290u)%2u) u=-u;
        speck(pixels,x+u,y+j-8,point.d-1.5f,c,30);
    }
}

static void field_wildlife(uint16_t *pixels, unsigned tick, unsigned night)
{
    static const struct visitor visitors[]={
        {786,292,368,0,FINCH,75}, {786,251,368,0,SKIPPER,8},
        {786,563,199,0,FINCH,131}, {789,181,263,0,FINCH,14},
        {791,516,316,0,FINCH,27}, {791,264,323,0,SKIPPER,91},
        {801,145,244,20,MOTH,77}, {801,52,219,15,MOTH,145},
        {796,409,350,22,MOTH,109}, {829,438,428,20,MOTH,12},
        {826,170,643,0,FINCH,16}, {805,690,389,0,SKIPPER,30},
    };
    for (unsigned i=0;i<sizeof(visitors)/sizeof(*visitors);++i)
        if (visitors[i].map==active)
            draw_visitor(pixels,&visitors[i],tick,night);
}
#endif
