# Wishes of Tomorrow on macOS

This experimental native port builds an x86-64 Mac executable. Apple silicon requires Rosetta 2. The original field engine still handles movement, scripts and collisions. The scene preview changes how the field is drawn. Melting Mile adds visible encounters once you have a battle-ready party.

## Source map

Paths below start at the assembled game source root.

| If you want to… | Start here |
|---|---|
| Understand the native runtime | Read docs/ARCHITECTURE.md, then platform/main.c and platform/frame.c. The upstream Linux and Windows build guide does not describe the Mac port. |
| Change the Mac build | Follow Makefile.native into platform/target.mk, platform/Makefile and platform/build_glue/fix_macho_game_base.py. |
| Trace a frame | Follow src/field_camera.c through platform/ppu.c, platform/north_scene.c and platform/video.c. |
| Inspect the preview | Start with platform/dramatic_shape/world.py for vegetation and terrain, platform/diorama.h for projection, platform/solid_world.c for box intersections and platform/north_scene.c for map loading, depth and actor occlusion. |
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

## Visible encounters

From the overlay root, run `./"Play Preview.command"` after building. It uses `.validation/preview-profile`. To restart from a backup, close the game, move that folder aside and copy the entire backup into its place. To return to your installed game, close the preview and open your usual launcher. The profiles are independent.

Munen Village has no wild encounter table. Follow the story until the north exit opens. On Melting Mile, look for moving sprites in the blue grass to either side of the path. Walk onto one to battle. Up to six can wander, approach or retreat. Shiny individuals use their alternate palette and sparkle. The visible individual carries into battle, including when wild randomization is enabled. Repel can leave the grass empty. Scripted encounters and other routes keep their usual rules.

Press **5** on the field to switch between visible and classic encounters for this session. Look for a label at the bottom of the screen. Launch with `WISHES_CLASSIC=1 "./Play Preview.command"` to start in classic mode. **3** switches the renderer independently. Roaming positions are temporary and regenerate after Continue. During dialogue, sprites may disappear until you regain control.

The overlay's `wild/install.py` connects the field input and battle hooks during assembly and applies the native battle, animation and Bag fixes. Edit `wild/visible.h` in the overlay. Its assembled copy is included by `src/wild_encounter.c`. To compare the generated individual with the one entering battle, launch with `WISHES_WILD_TRACE=1` and compare the latest spawn and battle hashes for that slot.

## Check the scene preview

With scene caches installed, walk around Munen Village, pass behind a roof and enter the first house. Use 3 to compare the field renderer with the original presentation. When story progress allows, take the north exit to Melting Mile. The angled field renderer is on by default throughout the game. On the three original layouts (786, 54 and 789), **4** also switches to a north-up comparison view. Menus and battles retain their normal presentation. The visible wild encounter system remains specific to Melting Mile.

The baker uses the game’s map graphics, collision and elevation flags. Detailed village, snow and vegetation models supplement automatic terrain and prop extrusion. Special interiors, animated maps and unusual tilesets can need additional tuning. In particular, a collision flag alone cannot describe an object's exact shape. Use **3** if you need the original view for a puzzle.

To rebuild geometry after editing the scene rules, run these commands in the assembled tree after compiling.

```sh
scene=build/native64/DramaticShape
python3 platform/dramatic_shape/build_maps.py --world "$scene"
python3 platform/dramatic_shape/world.py "$scene"
```

To rebake specific layouts, append their numeric IDs to the last command. The build expects one atlas per layout (shared by hard links), a .vox file of solid boxes, a .floor file of surface colors and support heights, and outdoor border textures where available. The original comparison scenes also use .scene files.

If the preview is missing, check the DramaticShape directory beside the executable for the corresponding layout files. For example, Melting Mile needs 789.vox and 789.floor for the angled camera. If the process fails before the title screen, use `otool -L build/native64/pokeemerald-native` and check that the SDL2 library contains an x86_64 slice with `lipo -archs build/SDL2-2.0.0.dylib`.

## Development notes

The Mac runtime currently selects silent output in platform/main.c. The executable uses a fixed image base for packed script addresses. Its low battle stack asks macOS for free space below 128 MiB so it can coexist with Rosetta. Keep the build in its own directory and use trusted local inputs.

Replay diagnostics may warn about the upstream symbol map on macOS. Some task names appear as raw addresses. For a save check, compare the player name, map, position and save counter before and after Continue.
