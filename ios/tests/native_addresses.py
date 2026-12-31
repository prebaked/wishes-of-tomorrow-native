"""Run focused ARM64 tests on functions from the patched game, without player data."""
from pathlib import Path
import re
import subprocess
import tempfile

src = Path("game/src")


def source(name):
    return (src / (name + ".c")).read_text()


def function(name, symbol):
    match = re.search(r"^[\w *]+\b" + symbol + r"\([^;\n]*\)\n\{.*?^\}", source(name), re.M | re.S)
    if not match:
        raise ValueError(symbol)
    return match.group()


def check(label, code):
    prefix = """
#include <assert.h>
#include <stdint.h>
#include <string.h>
#include <stdlib.h>
typedef int16_t s16;
typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
_Static_assert(sizeof(void *) == 8, "64-bit test");
"""
    with tempfile.TemporaryDirectory() as folder:
        exe = Path(folder) / "test"
        subprocess.run(["clang", "-std=c17", "-Wall", "-Wextra", "-Wno-unused-parameter", "-Werror", "-O1",
                        "-fsanitize=address,undefined", "-fno-sanitize-recover=all",
                        "-x", "c", "-", "-o", exe], input=prefix + code, text=True, check=True)
        subprocess.run([exe], check=True)
    print(label, "passed", flush=True)


for version in ("pokedex", "pokedex_plus_hgss"):
    check(version, """
static u16 tiles[1024];
static void *GetBgTilemapBuffer(u32 bg) { assert(bg == 3); return tiles; }
""" + function(version, "SetSearchRectHighlight") + """
int main(void) {
    assert((uintptr_t)tiles > UINT32_MAX);
    for (int i = 0; i < 1024; ++i) tiles[i] = 0xfd23;
    SetSearchRectHighlight(3, 29, 30, 3);
    SetSearchRectHighlight(4, 31, 31, 2);
    for (int i = 0; i < 1024; ++i)
        assert(tiles[i] == (i / 32 >= 30 && i % 32 >= 29 ? 0x3d23 : 0xfd23));
}
""")


check("Follower dialogue", """
struct FollowerMsgInfoExtended { const u8 *text; int textSpread; };
static unsigned pick, calls;
static unsigned Random(void) { ++calls; return pick; }
""" + function("event_object_movement", "ChooseFollowerText") + """
int main(void) {
    u8 strings[] = {1,2,3,4};
    const u8 *choices[] = {strings, strings+1, strings+2, strings+3};
    struct FollowerMsgInfoExtended info = {strings, 0};
    assert(ChooseFollowerText(&info) == strings && !calls);
    info.text = (const u8 *)choices;
    info.textSpread = 1;
    for (unsigned n = 4; n > 0; --n) {
        for (pick = 0; pick < 8; ++pick)
            assert(ChooseFollowerText(&info) == choices[pick % n]);
        choices[n-1] = NULL;
    }
    assert(!ChooseFollowerText(&info) && calls == 32);
}
""")


check("Task callbacks and packed words", """
#define COMMON_DATA
#define TRUE 1
#define FALSE 0
typedef int32_t s32;
typedef u8 bool8;
""" + (src.parent / "include/task.h").read_text() +
      re.sub(r"^#include .*", "", source("task"), flags=re.M) + """
static int score;
static void add(u8 id) { score += 1 + id; }
static void subtract(u8 id) { score -= 1 + id; }
int main(void) {
    ResetTasks();
    u8 a = CreateTask(TaskDummy, 1), b = CreateTask(TaskDummy, 1);
    SetTaskFuncWithFollowupFunc(a, SwitchTaskToFollowupFunc, add);
    SetTaskFuncWithFollowupFunc(b, SwitchTaskToFollowupFunc, subtract);
    SetWordTaskArg(a, 14, 0xfedcba98);
    RunTasks();
    RunTasks();
    assert(score == -1 && GetWordTaskArg(a, 14) == 0xfedcba98);
    DestroyTask(a);
    assert(CreateTask(TaskDummy, 1) == a && !sFollowup[a]);
    ResetTasks();
    assert(!sFollowup[b]);
}
""")


check("Text sprite slot reuse", """
#define MAX_SPRITES 64
#define assertf(c, ...) assert(c)
struct Sprite { s16 data[8]; };
static struct Sprite gSprites[MAX_SPRITES+1], sDummySprite;
static const u32 *sTextSources[MAX_SPRITES+1];
""" + "".join(function("sprite", fn) for fn in
              ("ResetSprite", "StorePointerInSpriteData", "GetSrcPtrFromSprite")) + """
int main(void) {
    u32 words[2] = {17, 22};
    struct Sprite *s = &gSprites[63];
    s->data[6] = 123;
    StorePointerInSpriteData(s, words);
    StorePointerInSpriteData(gSprites, words+1);
    assert(GetSrcPtrFromSprite(s) == words && s->data[6] == 123);
    ResetSprite(s);
    assert(!sTextSources[63] && *GetSrcPtrFromSprite(gSprites) == 22);
}
""")


check("Record exchange block boundaries", """
#define BUFFER_CHUNK_SIZE 200
#define min(a,b) ((a)<(b)?(a):(b))
""" + function("record_mixing", "CopyRecordChunk") + """
int main(void) {
    u8 dest[BUFFER_CHUNK_SIZE];
    for (u32 size = 199; size <= 401; ++size) {
        u8 *bytes = malloc(size);
        memset(bytes, 7, size);
        for (u32 block = 0; block <= size / BUFFER_CHUNK_SIZE; ++block) {
            CopyRecordChunk(dest, bytes, size, block);
            for (unsigned j = 0; j < BUFFER_CHUNK_SIZE; ++j)
                assert(dest[j] == (block * BUFFER_CHUNK_SIZE + j < size ? 7 : 0));
        }
        free(bytes);
    }
}
""")


check("Relocated event data and speaker labels", """
struct ScriptContext { uintptr_t word; u32 mOffset; const u8 *scriptPtr; };
static uintptr_t ScriptReadWord(struct ScriptContext *ctx) { return ctx->word; }
static const u8 *sVirtualBase;
static u32 sVirtualOrigin;
static u8 *sEventBase;
#define SP_NAME_COUNT 1
#define SPEAKER_TIER_DEFAULT 0
#define WotShowSpeakerPortrait(arg) ((void)(arg))
#define WotHideAutoPortrait() ((void)0)
static const u8 *gSpeakerName, *gSpeakerNamesTable[] = {(const u8 *)"name"};
static u8 sSpeakerTier, gSpeakerNameTiers[] = {2};
""" + function("scrcmd", "ReadVirtualAddress") +
      function("mystery_event_script", "ReadEventAddress") +
      function("field_name_box", "SetSpeaker") + """
int main(void) {
    u8 data[60];
    struct ScriptContext ctx = {0};
    sVirtualBase = sEventBase = data;
    sVirtualOrigin = ctx.mOffset = 0xfffffff0;
    ctx.word = 5;
    assert(ReadVirtualAddress(&ctx) == data + 21);
    assert(ReadEventAddress(&ctx) == data + 21);
    sVirtualBase = data + 24;
    sVirtualOrigin = 12;
    assert(ReadVirtualAddress(&ctx) == data + 17);
    ctx.word = 0;
    SetSpeaker(&ctx);
    assert(gSpeakerName == gSpeakerNamesTable[0] && sSpeakerTier == 2);
    ctx.word = (uintptr_t)data;
    SetSpeaker(&ctx);
    assert(gSpeakerName == data && !sSpeakerTier);
}
""")


factory = source("battle_factory_screen")
assert "sPokeballGray_Pal[37]" not in factory
assert factory.count("sInterface_Pal[5]") == 3
assert "pal[ARRAY_COUNT(sSwapText_Pal)]" in function("battle_factory_screen", "Swap_PrintMonSpeciesAtFade")


check("Channel clear", """
#define ID_NUMBER 42
#define MAX_DIRECTSOUND_CHANNELS 12
typedef int32_t s32;
struct SoundChannel { u8 statusFlags; uintptr_t other; };
struct CgbChannel { u8 statusFlags; u32 other; };
struct SoundInfo {
    u32 ident;
    struct SoundChannel chans[MAX_DIRECTSOUND_CHANNELS];
    struct CgbChannel *cgbChans;
    void (*CgbOscOff)(int);
};
static struct SoundInfo state;
#define SOUND_INFO_PTR (&state)
static int calls;
static void off(int i) { assert(i == ++calls); }
""" + function("m4a", "SoundClear") + """
int main(void) {
    struct CgbChannel extra[4];
    memset(extra, 1, sizeof(extra));
    memset(state.chans, 1, sizeof(state.chans));
    state.ident = ID_NUMBER;
    state.CgbOscOff = off;
    state.cgbChans = extra;
    SoundClear();
    assert(calls == 4 && state.ident == ID_NUMBER);
    for (int i = 0; i < 4; ++i) assert(!extra[i].statusFlags && extra[i].other);
    for (int i = 0; i < MAX_DIRECTSOUND_CHANNELS; ++i)
        assert(!state.chans[i].statusFlags && state.chans[i].other);
}
""")


# Model an image whose low word is zero. All small values would be
# relocated here if the decoder treated every operand as an address.
check("Script literals at a 4 GiB boundary", """
struct ScriptContext { const u8 *scriptPtr; };
static uintptr_t ios_ptr(u32 word) { return 0x100000000UL + word; }
""" + (src.parent / "include/constants/speaker_names.h").read_text() +
      function("script", "ScriptPeekWord") + function("script", "ScriptReadWord") + """
int main(void) {
    u8 bytes[9] = {0,0,0,0,0,0x34,0x12,0x85,0};
    for (unsigned id = 0; id < SP_NAME_COUNT; ++id) {
        bytes[1] = id;
        struct ScriptContext ctx = {bytes+1};
        assert(ScriptPeekWord(&ctx) == id && ctx.scriptPtr == bytes+1);
        assert(ScriptReadWord(&ctx) == id && ctx.scriptPtr == bytes+5);
        assert(ScriptReadWord(&ctx) == 0x100851234UL && ctx.scriptPtr == bytes+9);
    }
}
""")
