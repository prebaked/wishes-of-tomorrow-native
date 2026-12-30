"""Exercise the host binary with a separate copy of a disposable test save per route."""
from collections import Counter
import os
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tempfile
import zlib

TESTS = Path(__file__).resolve().parent


def checksum(data, offset):
    value = sum(struct.unpack_from("<992I", data, offset)) & 0xFFFFFFFF
    return (value + (value >> 16)) & 0xFFFF


def set_destination(path, group, number, x, y):
    # Use the engine's Continue warp so it rebuilds the objects at the destination.
    data = bytearray(path.read_bytes())
    assert len(data) == 28 + 131072
    assert zlib.crc32(data[28:]) == struct.unpack_from("<I", data, 24)[0]
    for start in range(28, 28 + 28 * 4096, 4096):
        section, old = struct.unpack_from("<HH", data, start + 4084)
        if section not in (0, 1):
            continue
        assert checksum(data, start) == old, "Expected an ordinary manual save"
        if section == 0:
            assert not data[start + 9] & 1, "Continue warp already in use"
            data[start + 9] |= 1
        else:
            struct.pack_into("<bbbxhh", data, start + 12, group, number, -1, x, y)
        struct.pack_into("<H", data, start + 4086, checksum(data, start))
    struct.pack_into("<I", data, 24, zlib.crc32(data[28:]))
    path.write_bytes(data)


def run(folder, profile, route, *destination):
    home = folder / route
    fixture = home / "tmp/WishesQA9"
    fixture.mkdir(parents=True)
    for ext in ("sav", "rtc"):
        shutil.copyfile(profile / f"pokeemerald.{ext}", fixture / f"pokeemerald.{ext}")
    save = fixture / "pokeemerald.sav"
    set_destination(save, *destination)
    original = save.read_bytes()
    shutil.copyfile(TESTS / (route + ".replay"), fixture / "check.replay")
    subprocess.run([TESTS.parent / "macgame", "battlecheck"], cwd=home, check=True,
                   timeout=60, env=dict(os.environ, HOME=str(home), WISHES_LIVE_WILD="0"))
    assert save.read_bytes() == original

    def read(name):
        lines = (fixture / f"{name}.txt").read_text().splitlines()
        return dict(line.split("=", 1) for line in lines if "=" in line)

    end = read({"transfer": "done", "party": "out"}.get(route, "walked"))
    assert end["callback2"] == "CB2_Overworld"
    assert end["script_running"] == end["controls_locked"] == end["flash_dirty_writes"] == "0"
    if route != "transfer":
        assert read("walked")["pos"] != read("loaded")["pos"]
    if route == "party":
        assert read("posed")["controls_locked"] == "1"
        assert read("dismiss")["controls_locked"] == "0"
        assert read("nav")["callback2"] != "CB2_Overworld"
    if route == "mart":
        assert read("buy")["callback2"] != "CB2_Overworld"
        assert read("resell")["callback2"] != "CB2_Overworld"
        assert (fixture / "buy.ppm").read_bytes() != (fixture / "step3.ppm").read_bytes()
    if route == "pc":
        assert read("cursor")["callback2"] != "CB2_Overworld"
    if route == "transfer":
        assert read("deposited")["pc_box0_count"] == "1" and end["pc_box0_count"] == "0"
        assert int(read("deposited")["party_count"]) + 1 == int(end["party_count"])
        assert Counter(read("loaded")["party_species"].split(",")) == Counter(end["party_species"].split(","))
    print(route, "passed")


if __name__ == "__main__":
    source = Path(sys.argv[1]).resolve()
    output = Path(tempfile.mkdtemp(prefix="wishes-field-")).resolve()
    print("Private test output in", output)
    run(output, source, "mart", 2, 4, 6, 3)
    run(output, source, "party", 0, 72, 9, 15)
    run(output, source, "pc", 2, 2, 11, 4)
    run(output, source, "transfer", 2, 2, 11, 4)
