"""Run the build 13 ARM64 story regression in a new disposable profile."""
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import tempfile

TESTS = Path(__file__).resolve().parent
PORT = TESTS.parent
GAME = PORT / "game"


def instrument(path, content, directory):
    """Compile one extra host object with the normal game compiler flags."""
    platform = path.parent.name == "platform"
    obj = "../mac/" + ("p/" + path.name if platform else str(path.relative_to(GAME).with_suffix(""))) + ".o"
    _, command, cwd = next(job for job in jobs if job[0] == obj)
    target = directory / (path.parent.name + "_" + path.stem + ".o")
    objects[objects.index(obj)] = str(target)
    # The preprocessor resolves includes relative to the source directory.
    with tempfile.NamedTemporaryFile(dir=path.parent, suffix=".c", mode="w") as source:
        source.write(content)
        source.flush()
        original = path.relative_to(GAME / cwd)
        replacement = Path(source.name).relative_to(GAME / cwd)
        command = command.replace(("../" if platform else "") + obj, str(target)).replace(f" {original} ", f" {replacement} ")
        subprocess.run(["bash", "-eo", "pipefail", "-c", command], cwd=GAME / cwd, check=True)


def build(directory):
    groups = json.loads((GAME / "data/maps/map_groups.json").read_text())
    active = (GAME / "data/maps/groups.inc").read_text().split("gMapGroups::")[-1]
    sizes = [len(groups[g]) if f".4byte {g}\n" in active else 0 for g in groups["group_order"]]
    audit = "\nstatic const int groupSizes[]={" + ",".join(map(str, sizes)) + "};\n"
    audit += (TESTS / "audit.c").read_text() + "\n" + (TESTS / "driver.c").read_text()
    for name, before, after in [
        ("src/fieldmap.c", None, "\nvoid qaInit(void){InitMapLayoutData(&gMapHeader);}\n"),
        ("src/wild_encounter.c", None, audit),
        ("src/main.c", "    u16 keyInput = REG_KEYINPUT ^ KEYS_MASK;",
         "    extern u16 qaKeys(u16);\n    u16 keyInput = qaKeys(REG_KEYINPUT ^ KEYS_MASK);"),
        ("platform/main.c", ".skip_drawing = o->test_runner && o->replay_path == NULL && o->screenshot_path == NULL,",
         '.skip_drawing = getenv("FAST") != NULL,'),
        ("platform/frame.c", "if (!frame.config.skip_drawing)",
         "if (!frame.config.skip_drawing || qaDraw)"),
    ]:
        path = GAME / name
        code = path.read_text()
        if before and before not in code:
            raise RuntimeError(f"Check instrumentation in {path}")
        code = code.replace(before, after) if before else code + after
        if name == "platform/frame.c":
            code = "extern int qaDraw;\n" + code
        instrument(path, code, directory)
    (directory / "objects").write_text("\n".join(objects))
    subprocess.run([
        "clang", "-framework", "Foundation", "../mac/History.o", "-target", "arm64-apple-macos13",
        "-I../SDL2-2.32.10/include", "../macbridge.c", "../WishesTrace.c", "@" + str(directory / "objects"),
        "-Wl,-no_fixup_chains", "-Wl,-dead_strip", "-Lbuild", "-lSDL2-2.0.0",
        "-Wl,-rpath," + str(GAME / "build"), "-o", str(directory / "test"),
    ], cwd=GAME, check=True)


def run(directory, audit=False):
    profile = directory / ("tables" if audit else "story")
    profile.mkdir()
    if audit:
        # Reopen the test profile so the engine can supply an active party.
        fixture = profile / "tmp/WishesQA9"
        fixture.mkdir(parents=True)
        for name in ("pokeemerald.sav", "pokeemerald.rtc"):
            shutil.copy2(directory / "story/Test" / name, fixture / name)
        (fixture / "check.replay").write_text(
            "wait 180\npress START\nwait 100\npress A\nwait 300\n" + "press A\nwait 17\n" * 145
        )
    else:
        fixture = profile
        opening = (PORT / "save.replay").read_text().split("hold RIGHT")[0]
        (profile / "save.replay").write_text(opening + "wait 2000000\n")
        (profile / "route").write_bytes((TESTS / "story.route").read_bytes())
    env = dict(os.environ, HOME=str(profile), FAST="1", WISHES_CLASSIC="0", WISHES_WILD_TRACE="1")
    env.pop("AUDIT", None)
    env.pop("STORY", None)
    env["AUDIT" if audit else "STORY"] = "1"
    subprocess.run([directory / "test", "battlecheck" if audit else "savecheck"], cwd=profile, env=env, check=True, timeout=600)
    log = (fixture / "startup.txt").read_text()
    if audit:
        result = re.search(r"RESULT .*", log)
        if not result or "habitats=163 actors=163 art=1571 missing=0" not in result[0]:
            raise RuntimeError("Inspect the habitat and artwork totals")
        print(result[0])
    else:
        if not re.search(r"QA \d+ map=0.103 xy=16,14 ready=1 battle=0 .*clear=1 .*story=1{15}", log):
            raise RuntimeError("The route did not return to Shin-Tokyo after credits")
        print("Postgame reached after", log.count("QA battle=0 "), "battles")


if __name__ == "__main__":
    directory = Path(tempfile.mkdtemp(prefix="wishes-replay-")).resolve()
    print("Test output in", directory, flush=True)
    os.chdir(PORT)
    # Reuse the generated compile graph without starting a production build.
    scope = {}
    exec((PORT / "macbuild.py").read_text().split("P('../macobjs').write_text")[0], scope)
    jobs, objects = scope["jobs"], scope["objs"]
    build(directory)
    run(directory)
    run(directory, audit=True)
