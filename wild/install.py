"""Apply the preview hooks after upstream assembly. Fail on source drift."""
from pathlib import Path
import shutil
import sys

root = Path(sys.argv[1])
here = Path(__file__).resolve().parent

def insert(file, marker, code, after=False):
    path = root / file
    text = path.read_text()
    if code in text:
        return
    if text.count(marker) != 1:
        raise SystemExit('Unexpected source version in ' + file)
    path.write_text(text.replace(marker, marker+code if after else code+marker))

shutil.copy2(here/'visible.h', root/'src/visible.h')
insert('src/wild_encounter.c', 'bool8 StandardWildEncounter(u16', '#include "visible.h"\n\n')
insert('src/wild_encounter.c','                // try a regular wild land encounter','                if (WishesWildReplacesSteps())\n                    return FALSE;\n')
insert('src/field_control_avatar.c','    if (input->checkStandardWildEncounter && CheckStandardWildEncounter', '''    extern bool8 WishesWildStep(s16, s16, bool8);
    if (WishesWildStep(position.x, position.y, input->tookStep))
        return TRUE;

''')
insert('src/overworld.c','static bool32 LoadMapInStepsLocal(u8 *state, bool32 a2)\n{\n','''    extern void WishesWildReset(void);
    if (*state == 0)
        WishesWildReset();
''', True)
insert('platform/frame.c','    extern void WishesToggleVoxel(void);','''    extern void WishesWildToggle(void) __attribute__((weak_import));
    if (event->type == SDL_KEYDOWN && !event->key.repeat && event->key.keysym.scancode == SDL_SCANCODE_5 && WishesWildToggle)
        WishesWildToggle();
''')
# Native VBlank still runs once before CB2_InitBattle installs the battle callbacks.
insert('src/battle_transition.c', '        FREE_AND_SET_NULL(sTransitionData);', '''        // Detach the transition handlers before their backing storage is freed.
        SetVBlankCallback(NULL);
        SetHBlankCallback(NULL);
        DmaStop(0);
''')
# Wishes' macros target a 32-bit GBA. The native packed CMD_ARGS and NATIVE_ARGS
# fields are pointers, except for the explicit 32-bit integer operands below.
import re
macros = root/'asm/macros/battle_script.inc'
def pointer_width(match):
    token = match.group(1)
    if token.lstrip(chr(92)) in {'flags','status','sidestatus','terrainFlags','value'}:
        return match.group(0)
    if token not in ('1f','NULL') and not token.startswith(chr(92)):
        raise ValueError('Unclassified battle operand ' + token)
    return match.group(0).replace('.4byte','.8byte')
before = macros.read_text()
after = re.sub(r'(?m)^\s*\.4byte\s+(\S+)',pointer_width,before)
if before != after:
    macros.write_text(after)
# In singles the two unoccupied positions are 0xff, not valid function indices.
controllers = root/'src/battle_controllers.c'
text = controllers.read_text()
if '// Only doubles have a second pair of controllers.' not in text:
    start=text.index('            // Player 2\n', text.index('bool32 isOpponent1Recorded;'))
    end=text.index('\n        }\n\n        bool32 bufferPartyOrders;', start)
    block='\n'.join(('    '+line if line and not line.startswith('#') else line) for line in text[start:end].splitlines())
    controllers.write_text(text[:start]+'            // Only doubles have a second pair of controllers.\n            if (isDouble)\n            {\n'+block+'\n            }'+text[end:])

# In x86 GAS, slash otherwise begins a comment. This affects animation
# argument counts and turns scaled song volumes into unintended opcodes.
insert('Makefile.native','  ASFLAGS += --defsym NATIVE_POINTER_SIZE_8=1\n',
       '  ifeq ($(TARGET_OS),macos)\n    ASFLAGS += --divide\n  endif\n',True)

# Synchronous Bag setup cannot finish a DMA request without a native VBlank.
bag = root/'src/item_menu.c'
before = bag.read_text()
busy = '    while (MenuHelpers_ShouldWaitForLinkRecv() != TRUE && SetupBagMenu() != TRUE && MenuHelpers_IsLinkActive() != TRUE)\n        {};'
idle = '    if (!MenuHelpers_ShouldWaitForLinkRecv())\n        SetupBagMenu();'
if busy in before:
    bag.write_text(before.replace(busy,idle))
elif idle not in before:
    raise SystemExit('Unexpected Bag callback')

# Resolve active game connections at runtime. A layout can back several maps.
insert('src/field_camera.c','u16 WishesSceneLayout(int *x, int *y, int *fade, int *colour)', '''int WishesNeighbors(int *out, int capacity)
{
    const struct MapConnections *links = gMapHeader.connections;
    int count = 0;
    if (!links || !gMapHeader.mapLayout)
        return 0;
    for (int i=0; i<links->count && count<capacity; ++i)
    {
        const struct MapConnection *link = links->connections+i;
        const struct MapHeader *other = GetMapHeaderFromConnection(link);
        if (!other || !other->mapLayout)
            continue;
        int x=link->offset, z=link->offset;
        switch (link->direction)
        {
        case CONNECTION_NORTH: z=-other->mapLayout->height; break;
        case CONNECTION_SOUTH: z=gMapHeader.mapLayout->height; break;
        case CONNECTION_WEST: x=-other->mapLayout->width; break;
        case CONNECTION_EAST: x=gMapHeader.mapLayout->width; break;
        default: continue;
        }
        out[count*3]=other->mapLayoutId;
        out[count*3+1]=x*16;
        out[count*3+2]=z*16;
        count++;
    }
    return count;
}

''')

# Preserve the native window mask (caves, blackouts and the Battle Pyramid).
insert('platform/ppu.c', '        out[x] = ppu_blend_pixel(regs, &targets, (layers.window[x] & PPU_WINDOW_EFFECTS_ENABLE) != 0);',
       '        if (!(layers.window[x] & 14u)) wishes_layers[line][x]=254;\n')
camera=root/'src/field_camera.c'
text=camera.read_text()
guard='if (gMain.callback2 != CB2_Overworld || !gMapHeader.mapLayout || GetFlashLevel())'
if guard in text:
    camera.write_text(text.replace(guard,guard.replace(' || GetFlashLevel()', '')))
insert('src/field_camera.c','int WishesNeighbors(int *out, int capacity)', '''int WishesTileChanged(int x, int z)
{
    const struct MapLayout *m=gMapHeader.mapLayout;
    if (!m || !m->map || (unsigned)x>=(unsigned)m->width || (unsigned)z>=(unsigned)m->height)
        return 0;
    return (m->map[z*m->width+x]&MAPGRID_METATILE_ID_MASK) != MapGridGetMetatileIdAt(x+MAP_OFFSET,z+MAP_OFFSET);
}

''')

# Supply the renderer with the already blended clock, including script overrides.
insert('src/field_camera.c', 'int WishesTileChanged(int x, int z)', '''#include "../platform/atmosphere.h"
#include "constants/weather.h"
#include "field_weather.h"

void WishesAtmosphere(struct field_atmosphere *out)
{
    unsigned layout = gMapHeader.mapLayoutId;
    unsigned weather = GetCurrentWeather();
    unsigned light = gTimeBlend.altWeight;
    out->night = light < 256 ? 256 - light : 0;
    out->village = layout == LAYOUT_MUNEN_VILLAGE || layout == LAYOUT_MUNEN_VILLAGE_ACT2;
    out->air = AIR_STILL;
    if (gMapHeader.mapType == MAP_TYPE_INDOOR || gMapHeader.mapType == MAP_TYPE_SECRET_BASE
        || gMapHeader.mapType == MAP_TYPE_UNDERGROUND || gMapHeader.mapType == MAP_TYPE_UNDERWATER)
        return;

    switch (layout)
    {
    case LAYOUT_MUNEN_VILLAGE:
    case LAYOUT_MUNEN_VILLAGE_ACT2:
    case LAYOUT_MUNEN_VILLAGE_2:
    case LAYOUT_MELTING_MILE:
    case LAYOUT_MUNEN_LAKE:
    case LAYOUT_FROSTWOOD_TOWN:
    case LAYOUT_STAR_SUMMIT:
    case LAYOUT_STAR_SUMMIT_2:
    case LAYOUT_WALNUT_WOODS:
    case LAYOUT_MEGA_DIMENSION_WALNUT_WOODS:
    case LAYOUT_MEGA_DIMENSION_STAR_SUMMIT:
        out->air = AIR_SNOW;
        break;
    case LAYOUT_ASHLANDS:
    case LAYOUT_ASHLANDS_2:
    case LAYOUT_MEGA_DIMENSION_ASHLANDS:
        out->air = AIR_EMBERS;
        break;
    case LAYOUT_ASHLANDS_DESERT:
        out->air = AIR_DUST;
        break;
    case LAYOUT_HOT_SPRING:
        out->air = AIR_MIST;
        break;
    case LAYOUT_NATIONAL_PARK_ACT2:
    case LAYOUT_NATIONAL_PARK_ACT2_POSTGAME:
    case LAYOUT_MEGA_DIMENSION_NATIONAL_PARK:
    case LAYOUT_CELEBI_ISLAND:
    case LAYOUT_ROUTE_2:
    case LAYOUT_ROUTE_2_2:
    case LAYOUT_MEGA_DIMENSION_ROUTE2:
        out->air = AIR_LEAVES;
        break;
    case LAYOUT_SENNEN_VILLAGE:
    case LAYOUT_SENNEN_VILLAGE_2:
    case LAYOUT_TRADEWIND_TOWN:
        out->air = AIR_CLEAR;
        break;
    default:
        if (gMapHeader.mapType == MAP_TYPE_NONE)
            return;
        out->air = AIR_CLEAR;
    }

    switch (weather)
    {
    case WEATHER_DOWNPOUR:
    case WEATHER_RAIN_THUNDERSTORM:
    case WEATHER_RAIN: out->air = AIR_RAIN; break;
    case WEATHER_SNOW: out->air = AIR_SNOW; break;
    case WEATHER_VOLCANIC_ASH:
        if (out->air != AIR_LEAVES)
            out->air = AIR_EMBERS;
        break;
    case WEATHER_SANDSTORM:
        if (out->air != AIR_EMBERS)
            out->air = AIR_DUST;
        break;
    case WEATHER_FOG_HORIZONTAL:
    case WEATHER_FOG_DIAGONAL: out->air = AIR_MIST; break;
    }
}

''')

# Connection loads run before the next VBlank latches the new scroll.
# Carry the previous frame's origin across the same translation as the actors.
insert('src/field_camera.c','void WishesCameraCenter(int *, int *);', '''void WishesRebaseCamera(int dx, int dy)
{
    presentedCameraX -= dx * 16;
    presentedCameraY -= dy * 16;
}

''')
insert('src/fieldmap.c','        gCamera.y = old_y - gSaveBlock1Ptr->pos.y;\n','''#if PLATFORM_NATIVE
        extern void WishesRebaseCamera(int, int);
        WishesRebaseCamera(gCamera.x, gCamera.y);
#endif
''', True)

# Sprite classification for both voxel projections. Keep the original field untouched.
insert('src/field_camera.c', '        flags[i] = sprite < MAX_SPRITES ? sprites[sprite] : 0;\n', '''        if (sprite < MAX_SPRITES && gSprites[sprite].inUse && gSprites[sprite].callback == UpdateLightSprite)
            flags[i] = WISHES_LIGHT;
''', True)
insert('src/field_camera.c', '            sprites[object->spriteId] = WISHES_ACTOR | (object->noShadow ? 0 : WISHES_CAST_SHADOW);\n', '''        // The dining chairs in the starting house are seven world pixels high.
        if (gMapHeader.mapLayoutId == LAYOUT_LITTLEROOT_TOWN_BRENDANS_HOUSE_1F
            && object->spriteId < MAX_SPRITES && sprites[object->spriteId] && object->active
            && !object->isPlayer && !object->invisible
            && object->currentCoords.y == MAP_OFFSET+6
            && (object->currentCoords.x == MAP_OFFSET || object->currentCoords.x == MAP_OFFSET+3))
            sprites[object->spriteId] |= WISHES_SEATED;
''', True)

# Character colors have already been tinted by the field engine. Match a
# presented pixel against its own palette before restoring any of the source.
insert('src/field_camera.c', '/* The authored Taillow stands', '''u16 WishesCharacterColor(unsigned owner, u16 color)
{
    extern u8 gWishesPresentedSprite[128];
    if (owner >= 128 || gPaletteFade.active || gTimeBlend.altWeight >= 256
        || !MapHasNaturalLight(gMapHeader.mapType))
        return color;
    unsigned id = gWishesPresentedSprite[owner];
    if (id >= MAX_SPRITES || !gSprites[id].inUse)
        return color;
    unsigned offset = OBJ_PLTT_ID(gSprites[id].oam.paletteNum);
    for (unsigned i = offset + 1; i < offset + 16; ++i)
    {
        if (gPlttBufferFaded[i] != color)
            continue;
        unsigned original = gPlttBufferUnfaded[i];
        unsigned mix = (256 - gTimeBlend.altWeight) * 3 / 4;
        unsigned result = 0;
        for (unsigned shift = 0; shift <= 10; shift += 5)
        {
            unsigned lit = (original >> shift) & 31;
            unsigned dim = (color >> shift) & 31;
            unsigned ch = dim + ((lit > dim ? lit - dim : 0) * mix + 128) / 256;
            result |= ch << shift;
        }
        return result;
    }
    return color;
}

''')

# Ambient scenery shares only the read-only follower graphics.
insert('src/field_camera.c', '#include "../platform/atmosphere.h"', '#include "../platform/ambient_art.h"\n')

# Preserve connection identity when different areas share a mesh.
insert('src/field_camera.c', 'int WishesTileChanged(int x, int z)', '#include "../platform/ambient_map.h"\n\n')
insert('src/field_camera.c', '        out[count*3]=other->mapLayoutId;', '        AmbientLink(count,link,other);\n')
