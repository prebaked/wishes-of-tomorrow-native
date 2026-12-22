"""Small field structures measured from the Munen Village snow tileset."""
def street_furniture(model):
    # The gate spans the northern road. Its continuous lintel needs its own
    # depth plane so the player can pass underneath while both pillars occlude.
    model.group='gate'
    left,right,foot=528,608,176
    model.ground_patch(left,112,right,foot,0x108)
    def panel(x0,x1,low,high,front,back,art_foot):
        for height in range(low,high):
            x=x0
            while x<x1:
                colour=model.pixel(x,art_foot-1-height)
                end=x+1
                while end<x1 and model.pixel(end,art_foot-1-height)==colour:
                    end+=1
                model.box(x,height,back,end,height+1,front,colour,colour)
                x=end
    for x in (left,right-16):
        panel(x,x+16,0,41,foot,foot-10,foot)
        model.box(x-1,0,foot-12,x+17,3,foot+1,model.pixel(x+2,174))
    panel(left,right,39,49,foot,foot-10,foot)
    model.box(left,49,foot-15,right,50,foot,model.pixel(565,116))
    for x in (536,600):
        gold=model.pixel(x,119)
        stone=model.pixel(x,115)
        model.box(x-2,47,foot-6,x+2,55,foot-2,gold,gold)
        model.box(x-5,52,foot-7,x+5,54,foot-1,stone)
        model.box(x-3,54,foot-6,x+3,56,foot-2,stone)

    # Source pixels outside these masks belong to adjoining snow or foliage.
    # Replace only the original fixture and let the camera reveal its profile.
    model.group='street lamps'
    for cx,gold_row in ((200,311),(328,311),(568,295),(264,135),(664,215)):
        base=gold_row+39
        colours={0x1526,0x298d,0x3a31,0x192c,0x1d92,0x2a78,0x377f,0x25f5}
        for row in range(gold_row-8,base-5):
            for x in range(cx-6,cx+6):
                if model.pixel(x,row) in colours:
                    under=model.ink(0x108,x,row)
                    model.box(x,-2,row,x+1,0,row+1,under)
        dark=model.pixel(cx,base-11)
        trim=model.pixel(cx,base-3)
        model.box(cx-6,0,base-6,cx+6,3,base,trim)
        model.box(cx-4,3,base-5,cx+4,5,base-1,trim)
        model.box(cx-1,5,base-4,cx+1,34,base-2,dark)
        for height in (11,22,31):
            model.box(cx-2,height,base-5,cx+2,height+2,base-1,dark)
        for level,half in ((0,2),(1,3),(2,4),(3,4),(4,5),(5,5),(6,4),(7,3),(8,2)):
            source=model.pixel(cx,gold_row+4-level)
            model.box(cx-half,35+level,base-3-half,cx+half,36+level,base-3+half,source,source)
    model.group='village signs'
    for x,top in ((306,317),(290,145)):
        # Painted panel rests on two feet. Stand the whole inscription upright.
        end=x+13; foot=top+17
        model.ground_patch(x,top,end,foot,0x108)
        wood=model.pixel(x+4,foot-3)
        for post in (x+2,end-4):
            model.box(post,0,foot-4,post+2,7,foot-1,wood)
        panel(x,end,5,16,foot-1,foot-4,foot)
