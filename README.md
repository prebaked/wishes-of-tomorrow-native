# Wishes of Tomorrow · native Mac port

Build and run Wishes of Tomorrow v1.3.1 as an x86-64 macOS application with SDL2. The angled voxel camera covers all 485 layouts referenced by the 604 compiled map entries. The build also prepares both tileset formats for the full source inventory. Disabled map groups remain disabled. Press **3** to compare with the original field view.

This is an unofficial source overlay. It downloads two pinned Git snapshots and assembles a local source tree. No ROM, compiled game, artwork, audio, save file or prebuilt scene is included in this repository. The Mac build runs silently. On Melting Mile, walk into a roaming Pokémon to battle it. Press **5** to switch between visible encounters and classic grass encounters.

After building into `game/`, double-click **Play Preview.command** for a separate local profile. Press Return at the title screen and Z to confirm. A new checkout starts with an empty profile. See [visible encounters](NAVIGATION.md#visible-encounters) for testing, controls and recovery.

[Navigation, controls and saves](NAVIGATION.md) · [Source selection](sources.json) · [Port changes](changes.patch)

The angled view adds local weather particles, dusk lighting, moving tree crowns and reflections along tagged shorelines. These effects use the existing voxel cache. See [lighting and weather](ios/README.md#voxel-atmosphere-in-build-18) for viewing locations and renderer tests.

## Build on Apple silicon

Use a directory without spaces. The current build assumes Homebrew under `/opt/homebrew`, an active Apple developer toolchain with the macOS SDK, and Rosetta 2 for the Intel executable. The build targets macOS 13 or newer. Allow several GB of free space. Linux, Windows and native arm64 builds of this overlay are unverified.

1. Install the command line tools if needed with `xcode-select --install`. Check `xcrun --show-sdk-path` before continuing.
2. Install the build dependencies with Homebrew. The SDL2 headers come from pkg-config. The runtime needs an Intel slice, so also download [SDL2-2.30.12.dmg](https://github.com/libsdl-org/SDL/releases/download/release-2.30.12/SDL2-2.30.12.dmg) and copy SDL2.framework from it into your Downloads directory.
3. Run the following in Terminal. Review the scripts before running them. The initial build compiles the asset tools and converts thousands of files.

```sh
brew install git python make pkgconf libpng sdl2 x86_64-elf-binutils zig
git clone https://github.com/prebaked/wishes-of-tomorrow-native.git
cd wishes-of-tomorrow-native
python3 assemble.py
SDL2_FRAMEWORK="$HOME/Downloads/SDL2.framework" ./build-mac.sh
```

The build uses Zig 0.17.1 and GNU x86_64 ELF binutils 2.47 on the development machine. It copies the framework binary into the build directory, adjusts its runtime name and signs the local copy ad hoc. It leaves the downloaded framework intact. Set `JOBS=3` before the build command to reduce concurrency.

## Play

From the repository root, start with a separate profile.

```sh
cd game
mkdir -p "$PWD/play-data"
./build/native64/pokeemerald-native --data-dir "$PWD/play-data"
```

Press Return for Start, Z to confirm and X to go back. Use the arrow keys to walk. Save in game and close the window. Repeat the last command from the same directory to continue. Keep the build directory in place because the executable uses it to find SDL2. See [the guide](NAVIGATION.md) for profile checks, more controls and renderer troubleshooting.

## How the overlay works

- [assemble.py](assemble.py) exports [the native platform](https://github.com/uehlbran/pokeemerald-expansion-native/tree/bb3fd057061cdd7e6a9e79b76abb41924ee44ecc) and [Wishes v1.3.1](https://github.com/jmaloney95/Wishes-Game/tree/43d3b2a2522269fb26d0cba5716a0c78bf4eff5f). The manifest selects Wishes files, including its trainer and audio converters, and removes incompatible modules. The patch adapts the combined source. The platform and tools directories supply additional Mac and rendering code.
- [build-mac.sh](build-mac.sh) builds the game, generates 865 layout caches from 164 tileset combinations and bakes the three original comparison scenes. The game loads the current map and its neighbors on demand. No external voxel mod is needed.
- The generated `game/` is ignored by Git. For an offline assembly use `python3 assemble.py --native /path/to/native-repo --wishes /path/to/wishes-repo` with Git repositories containing the pinned commits. The assembler refuses to overwrite an existing tree. Use `--out game-next` and pass `game-next` as the first argument to the build script for a fresh build. Back up profiles and local edits before retiring an old tree.
- If a build fails, check the first compiler error, `pkg-config --cflags sdl2`, and `lipo -archs "$HOME/Downloads/SDL2.framework/SDL2"`. The framework must list x86_64. Re-run the build command after fixing dependencies.

## Credits and scope

Wishes supplies the story, game logic and art through its own source distribution. The native runtime is based on uehlbran's port of pokeemerald-expansion, which builds on pret's work. See [the native platform license](LICENSE.native) for its limited scope. Read the assembled CREDITS.md, WISHES_CREDITS.md, WISHES_EXTRACTED_ASSETS_CREDITS.md and WISHES_README.md for upstream attribution and terms.

The Mac integration and scene pipeline adapt this runtime for Wishes. The scene work draws on roof and wall reconstruction concepts from [Dramatic Shape](https://github.com/scottcandy34/DramaticShapeVoxelMod-latest/tree/33dea39d52a36641bca9499ad8ad59774ac183ae). The preview uses local projection, material sampling and depth composition. Third-party rights remain with their respective owners. The native platform license does not grant rights to game content or SDL2.
