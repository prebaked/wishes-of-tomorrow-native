# Wishes of Tomorrow on macOS

This experimental native port builds an x86-64 Mac executable. Apple silicon requires Rosetta 2. The original field engine still handles movement, scripts and collisions. The scene preview changes how the field is drawn. Visible wild encounters are a proposal, not a current feature.

## Source map

Paths below start at the assembled game source root.

| If you want to… | Start here |
|---|---|
| Understand the native runtime | Read docs/ARCHITECTURE.md, then platform/main.c and platform/frame.c. The upstream Linux and Windows build guide does not describe the Mac port. |
| Change the Mac build | Follow Makefile.native into platform/target.mk, platform/Makefile and platform/build_glue/fix_macho_game_base.py. |
| Trace a frame | Follow src/field_camera.c through platform/ppu.c, platform/north_scene.c and platform/video.c. |
| Inspect the preview | See platform/dramatic_shape/scene_bake.py for projection and platform/north_scene.c for supported layouts and actor occlusion. |
| Find a map | Look up its name in data/maps, follow the layout ID in data/layouts/layouts.json and check the tileset headers in src/data/tilesets. |
| Trace an encounter | Find MAP_MELTING_MILE in src/data/wild_encounters.json. Follow TryGenerateWildMon and CreateWildMon in src/wild_encounter.c, including the randomizer, before battle setup. |
| Check save handling | Read platform/save_file.c and platform/save_convert.c before changing any structures. |

## Run a separate profile

From the assembled source root after building, keep the game data outside the build directory. Choose a fresh directory on first launch and reuse it to continue.

```sh
mkdir -p "$PWD/play-data"
./build/native64/pokeemerald-native --data-dir "$PWD/play-data" --keys
./build/native64/pokeemerald-native --data-dir "$PWD/play-data"
```

Use the arrow keys to move, Z to confirm, X to cancel, Return for Start and Backspace for Select. Use the in-game save command, close the window, relaunch with the same data directory and choose Continue. Back up the entire profile with the game closed. Avoid pointing experimental builds at your regular save.

The first command that runs the executable prints the active controls and profile paths, then exits. Confirm that `pokeemerald.sav`, `pokeemerald.rtc` and `settings.ini` all point inside `play-data`. A missing settings file on first launch means the defaults apply.

| Action | Default key |
|---|---|
| Left and right shoulder buttons | A and S |
| Fullscreen | F11 |
| Hold to fast-forward | Tab |
| Toggle fast-forward | Shift+Tab |

## Check the scene preview

With scene caches installed, walk around Munen Village, pass behind a roof and enter the first house. Use 3 to compare the field renderer with the original presentation. When story progress allows, take the north exit to Melting Mile. The north-up preview only targets layout IDs 786, 54 and 789. Menus and battles retain their normal presentation. A flat view outside these layouts is expected.

If the preview is missing, check the DramaticShape directory beside the executable for 786.scene, 54.scene and 789.scene. If the process fails before the title screen, use `otool -L build/native64/pokeemerald-native` and check that the SDL2 library contains an x86_64 slice with `lipo -archs build/SDL2-2.0.0.dylib`.

## Development notes

The Mac runtime currently selects silent output in platform/main.c. The executable uses a fixed image base for packed script addresses. Its low battle stack asks macOS for free space below 128 MiB so it can coexist with Rosetta. Keep the build in its own directory and use trusted local inputs.

Replay diagnostics may warn about the upstream symbol map on macOS. Some task names appear as raw addresses. For a save check, compare the player name, map, position and save counter before and after Continue.
