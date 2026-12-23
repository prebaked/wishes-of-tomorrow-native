"""Pack Wishes 4bpp artwork in Dramatic Shape's synthetic 8px tile order."""
from pathlib import Path
import struct
import tempfile
import subprocess


def tile_pixels(bank):
    raw = bank / "tiles.4bpp"
    if not raw.exists():
        raw = Path("build/assets-native") / bank / "tiles.png.4bpp"
    if raw.exists():
        return raw.read_bytes()
    with tempfile.TemporaryDirectory() as tmp:
        converted = Path(tmp) / "tiles.4bpp"
        subprocess.run(["tools/gbagfx/gbagfx", str(bank/"tiles.png"), str(converted)],check=True)
        return converted.read_bytes()


def read_palette(bank, index):
    local = bank / "palettes" / f"{index:02}.gbapal"
    generated = Path("build/assets-native") / bank / "palettes" / f"{index:02}.pal.gbapal"
    if local.exists() or generated.exists():
        return struct.unpack_from("<16H", (local if local.exists() else generated).read_bytes())
    lines = (bank / "palettes" / f"{index:02}.pal").read_text().splitlines()[3:19]
    colours = []
    for line in lines:
        r,g,b = map(int,line.split())
        colours.append((r>>3) | ((g>>3)<<5) | ((b>>3)<<10))
    return (colours+[0]*16)[:16]


def make_atlas(primary, secondary, split=512, palette_split=6, graphics=None):
    banks = (primary, secondary)
    graphics = graphics or banks
    sheets = [tile_pixels(bank) for bank in graphics]
    palettes = [read_palette(graphics[i >= palette_split], i) for i in range(13)]
    tiles = [(bank / "metatiles.bin").read_bytes() for bank in banks]
    atlas = bytearray(128 * 2048 * 2)
    for bank_index, metatiles in enumerate(tiles):
        for mid, layers in enumerate(struct.iter_unpack("<8H", metatiles)):
            if bank_index == 0 and mid >= split:
                break
            for quadrant in range(4):
                tile_id = ((split if bank_index else 0) + mid) * 4 + quadrant
                if tile_id >= 4096:
                    break  # Some banks include padding beyond the 10-bit map index.
                for y in range(8):
                    for x in range(8):
                        colour = 0
                        for entry in (layers[quadrant], layers[quadrant + 4]):
                            tile = entry & 1023
                            sx = 7 - x if entry & 1024 else x
                            sy = 7 - y if entry & 2048 else y
                            offset = (tile - (split if tile >= split else 0)) * 32 + sy * 4 + sx // 2
                            src = sheets[tile >= split]
                            if offset >= len(src):
                                continue
                            index = (src[offset] >> (4 * (sx % 2))) & 15
                            if index and entry >> 12 < len(palettes):
                                colour = palettes[entry >> 12][index]
                        row = tile_id // 16 * 8 + y
                        col = tile_id % 16 * 8 + x
                        struct.pack_into("<H", atlas, (row * 128 + col) * 2, colour)
    return atlas
