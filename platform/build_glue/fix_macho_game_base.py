"""Keep packed GBA script addresses valid at the Mach-O link address."""
from pathlib import Path
import struct
import sys

executable = Path(sys.argv[1])
with executable.open("r+b") as stream:
    magic, cpu, _, kind, _, _, flags, _ = struct.unpack("<8I", stream.read(32))
    if (magic, cpu, kind) != (0xFEEDFACF, 0x01000007, 2):
        raise ValueError("expected an x86_64 Mach-O executable")
    stream.seek(24)
    stream.write(struct.pack("<I", flags & ~0x200000))  # MH_PIE
