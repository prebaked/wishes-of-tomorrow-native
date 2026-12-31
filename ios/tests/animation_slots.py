"""Exercise the game's real task queue and callback tables without a save or display."""
from pathlib import Path
import subprocess
import tempfile
import replay

port = Path.cwd()
scope = {}
exec((port / "macbuild.py").read_text().split("P('../macobjs').write_text")[0], scope)
replay.jobs, replay.objects = scope["jobs"], scope["objs"]
replay.GAME = port / "game"

checks = r"""
#include <stdio.h>
extern void abort(void);
#define CHECK_SLOT(ok) do { if (!(ok)) { fprintf(stderr, "Slot check failed at %d\n", __LINE__); abort(); } } while (0)
int testAnimationSlots(void)
{
    unsigned delayed = 0;
    CHECK_SLOT((unsigned long)gSprites > 0xffffffffUL);
    for (int species = 1; species < NUM_SPECIES; ++species)
    {
        unsigned delay = gSpeciesInfo[species].frontAnimDelay;
        if (!delay) continue;
        delayed++;
        struct Sprite *s = &gSprites[species % MAX_SPRITES];
        unsigned anim = gSpeciesInfo[species].frontAnimId;
        CHECK_SLOT(anim < ARRAY_COUNT(sMonAnimFunctions));
        for (int summary = 0; summary < 2; ++summary)
        {
            ResetTasks();
            memset(gSprites, 0, sizeof(gSprites));
            if (summary)
                PokemonSummaryDoMonAnimation(s, species, TRUE);
            else
                DoMonFrontSpriteAnimation(s, species, TRUE, 0);
            SpriteCallback waiting = s->callback;
            for (unsigned t = 1; t < delay; ++t)
            {
                RunTasks();
                CHECK_SLOT(s->callback == waiting);
            }
            RunTasks();
            CHECK_SLOT(s->callback == sMonAnimFunctions[anim]);
            CHECK_SLOT(sIsSummaryAnim == summary);
            for (int i = 0; i < MAX_SPRITES; ++i)
                CHECK_SLOT(&gSprites[i] == s || !gSprites[i].callback);
            if (!summary)
            {
                s->callback = SpriteCallbackDummy;
                RunTasks();
            }
            CHECK_SLOT(!gTasks[0].isActive && !gTasks[1].isActive);
        }
        // Closing the summary before expiry must leave the slot reusable.
        ResetTasks();
        PokemonSummaryDoMonAnimation(s, species, TRUE);
        StopPokemonAnimationDelayTask();
        s->callback = SpriteCallbackDummy;
        for (unsigned t = 0; t <= delay; ++t) RunTasks();
        CHECK_SLOT(s->callback == SpriteCallbackDummy);
    }
    CHECK_SLOT(delayed && gSpeciesInfo[SPECIES_PIKACHU].frontAnimDelay);
    ResetTasks();
    memset(gSprites, 0, sizeof(gSprites));
    LaunchAnimationTaskForFrontSprite(&gSprites[0], ANIM_H_JUMPS);
    LaunchAnimationTaskForFrontSprite(&gSprites[MAX_SPRITES-1], ANIM_H_SLIDE);
    RunTasks();
    CHECK_SLOT(gSprites[0].callback == sMonAnimFunctions[ANIM_H_JUMPS]);
    CHECK_SLOT(gSprites[MAX_SPRITES-1].callback == sMonAnimFunctions[ANIM_H_SLIDE]);
    // A back animation selects one of three callbacks based on nature.
    ResetTasks();
    LaunchAnimationTaskForBackSprite(&gSprites[1], BACK_ANIM_H_VIBRATE - 1);
    RunTasks();
    unsigned variant = gNaturesInfo[GetNature(GetBattlerMon(0))].backAnim;
    CHECK_SLOT(gSprites[1].callback == sMonAnimFunctions[sBackAnimationIds[variant]]);
    printf("Checked delayed summary, cancellation and battle tasks for %u species entries and concurrent end slots\n", delayed);
    return 0;
}
"""
with tempfile.TemporaryDirectory() as folder:
    temp = Path(folder)
    source = replay.GAME / "src/pokemon_animation.c"
    replay.instrument(source, source.read_text() + checks, temp)
    (temp / "objects").write_text("\n".join(replay.objects))
    bridge = (port / "macbridge.c").read_text()
    start = bridge.index("int main(int argc")
    # Populate the native assembly relocations before accessing game data.
    (temp / "bridge.c").write_text(bridge[:start] + bridge[bridge.index("void wishes_sync_drawable", start):] + """
extern int testAnimationSlots(void);
int main(void) {
    for (const Fix *f = begin; f < end; ++f) memcpy(f->where, &f->value, f->size);
    return testAnimationSlots();
}
""")
    subprocess.run([
        "clang", "-framework", "Foundation", "../mac/History.o", "-target", "arm64-apple-macos13",
        "-I..", "-I../SDL2-2.32.10/include", temp/"bridge.c", "../WishesTrace.c", "@"+str(temp/"objects"),
        "-Wl,-no_fixup_chains", "-Wl,-dead_strip", "-Lbuild", "-lSDL2-2.0.0",
        "-Wl,-rpath,"+str(replay.GAME/"build"), "-o", temp/"test"
    ], check=True)
    subprocess.run([temp/"test"], cwd=temp, check=True, timeout=30)
