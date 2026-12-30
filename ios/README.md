# iOS development overlay · build 20

The pre-change source is on ios/xd-build11-snapshot. This snapshot targets the assembly at cb7845f. The root build describes the pinned dependencies. The artwork, generated assets, game, SDL, signatures, device configuration and profiles stay local. The upstream licenses and credits in the root README apply.

Use a separate working copy for iOS. Complete the root Mac build and copy the resulting game directory into this directory as game. Inside ios/game use `patch -p1 < ../native.patch`, then `bash ../events.sh` to refresh the event script object for the wider trainer pointers. The dry and plat files are filtered build inputs with the object order and platform compile commands. Keep the generated native data, preprocessor and DramaticShape directory.

Unpack SDL 2.32.10 into ios/SDL2-2.32.10 and apply sdl.patch there with patch -p1. Build its static iOS library with CMake and Xcode targeting arm64 and place libSDL2.a under sdlbuild/Release-iphoneos. Run these from ios with your own signing configuration, Wishes.mobileprovision and Icons.xcassets containing AppIcon.

    export PRODUCT_BUNDLE_IDENTIFIER=your.app.id DEVELOPMENT_TEAM=yourTeam
    python3 build.py && bash static.sh && python3 package.py
    cp save.replay continue.replay Wishes.app/
    codesign -f -s "$SIGNING_IDENTITY" --entitlements sign.plist Wishes.app
    codesign --verify --strict --deep Wishes.app

Export player data before any upgrade. Sign with the same identity and install over the same app. Never uninstall as a recovery step. The game uses a controller. LB plus B switches encounter modes, LB plus X switches voxels and LB plus Y changes camera. Visible encounters follow local land and Surf tables with one roaming individual and at least 32 exploration steps between rolls during a visit. Encounters retain the engine’s own rarity, abilities, Repel and double-battle handling. Special encounters keep their own triggers. The local recorder rotates four files under Documents/Diagnostics. Set DEVICE_ID and PRODUCT_BUNDLE_IDENTIFIER to use collect-wishes.py.

For isolated ARM64 Mac replays install a native SDL2 dylib in game/build and run python3 mac-check.py. The battlecheck argument uses the temporary profile under HOME/tmp/WishesQA9 containing check.replay and a disposable save plus clock. Set HOME to a private test directory. The default replay stream is deterministic. WISHES_LIVE_WILD=1 exercises live generation.

## Starting the game

Wishes opens on the game title screen. Press Start or tap to reach the main menu. **Continue** opens your manual save. **Load Autosave** shows up to ten checkpoints, newest first, with the location and local time of each save. Use Up and Down to select, Left and Right to switch pages, A to load or B to go back. You can also tap an entry. Selecting a checkpoint returns directly to the field. A later in-game save commits the restored progress to your manual save.

## Ambient Pokémon in build 20

The angled view uses 40 baby and first-stage Pokémon from the local game's follower sheets. The 185 scenery placements cover 22 distinct meshes and the second act of Munen. Species and perches are curated. Flights vary their rest times, and the field clock controls activity at dusk. These small background figures have no collisions, interactions, battle slots or Pokédex effects. Normal wild encounters and the original camera retain their existing rules.

| Place | What to watch for |
| --- | --- |
| Munen Village | Fletchling flies from a street lamp to the sign by the stairs. Pichu sits on another lamp near the lab. |
| Munen riverbank | Azurill bounces near the bank while Spheal swims in the water. |
| Munen Lake | A pair of Spheal slide across the ice at different speeds. |
| Melting Mile | Hoppip drifts above the trail and Cottonee travel together. |
| Walnut Woods | Swablu flies between the trees and the snow shelves. |
| Star Summit | Three Cleffa dance together at night. |
| National Park | Rowlet stays in the trees by day and glides at night. |
| Shin-Tokyo | Pidove lands on rooftops and Joltik rests on metalwork. |

From the repository root run `python3 ios/tests/habitats.py game` after assembling and baking the local game. It checks landing heights, bank and water placement, map bounds, warps and the starting positions of object events. The standalone atmosphere tests below exercise movement, both ends of flights, nighttime visibility, window masks, clipping and deterministic rendering with synthetic test art. The renderer takes its art from the existing game at runtime.

## Field rendering in build 19

The camera now applies the connection offset as the map changes. The northern and eastern connections of Melting Mile are covered in both directions by a frame-difference test. Run `python3 tests/crossings.py /path/to/disposable/profile` from the iOS directory after building the Mac test executable. Use an ordinary manual save past the introduction with the same save and clock files as the other field tests.

The two dining guests in the starting house sit above the chair cushions. Outdoor characters recover some of their original palette at night and retain a cool tint. The angled view anchors small light sources to the lantern fixtures in Munen, Frostwood and Shin-Tokyo. Silhouette smoothing runs on the terrain before characters and menus. It leaves straight lines and same-depth texture contrast alone.

Build 20 replaces the three original wildlife placeholders from build 19.

## Voxel atmosphere in build 18

The angled field view reads the game’s existing daylight blend and weather. In Munen Village, look for warm windowpanes and street lamps after dusk. Watch the bank reflected in the marked water below the main house. Look for drifting flakes and swaying conifer tips along Melting Mile, falling leaves and evening fireflies on Celebi Island, and embers in the Ashlands. Shadows soften with height. The effects are drawn before actors and the native window mask is restored at the end of the frame.

The particle count drops under sustained renderer load and recovers as frame time improves. The field camera still tracks the original scroll at the same speed. No new save fields, extra controls or regenerated artwork are needed. The alternate camera and original field remain available with the existing shortcuts.

Run the standalone renderer checks from the repository root with Clang on macOS.

```sh
clang -std=c17 -O1 -Wall -Wextra -Wconversion -Werror -fsanitize=address,undefined ios/tests/atmosphere.c -o /tmp/wishes-atmosphere
/tmp/wishes-atmosphere
```

These checks cover color arithmetic, repeatability, the reduced particle budget, depth rejection and shoreline occlusion. To test the whole game, use the field and story replays below. For visual review, compare the village by day and night, then open the pause menu, enter a building and switch back to the original field.

### Build 17 validation

The native build now preserves pointer width through shop fades, doors, dynamic menus and activity transitions. It initializes temporary objects before party poses, lets the frame driver advance graphics in DexNav and wireless lobbies, and keeps PC and Game Corner sprite callbacks from accessing released state. The PC handles empty slots and an empty cursor. Battle facilities check that their required data exists before starting a challenge or restoring the team.

The isolated ARM64 tests reached postgame after 58 story battles. Short direct-entry tests exercised 604 map IDs, including map templates and rooms with automatic exits. Separate wild battles selected 850 ordinary move IDs against one test opponent. These are bounded tests. They do not cover every combination of abilities, targets, terrain, or story flags. No multiplayer session was tested.

After running the host build, run `python3 tests/field.py /path/to/disposable-profile` with a directory containing a native manual save and clock from an early game with three healthy party members, DexNav first in the menu, and an empty Box 1. The test uses private copies. It checks shopping, a party pose, DexNav, PC cursor movement and a deposit and withdrawal. The original files stay in place.

### Build 14 validation

All ten checkpoints in a private test profile restored to the expected positions without writing to the manual save. The signed device replay covered the title, menu, cancellation and direct restore. A separate host test saved after a restore and reopened that position with Continue. The controller paths were tested with replays. Physical touch input still needs a hands-on check.

The checkpoint loader checks sector IDs, checksums, party size and map bounds. When changing map groups, update the group lengths in the save loader to match the enabled entries in `data/maps/groups.inc`.

## Build 13 validation

The fixes cover weather and fainting, party selection, field effects and travel, capture and naming, Hall of Fame, reset after credits and reloading maps with no NPCs.

An isolated ARM64 run passed from New Game through the final capture, credits, Continue at the Rebel Hideout and movement in Shin-Tokyo. The run used test-only team boosts, healing and capture supplies. It recorded 58 battles, including nine losses and a capture. An independent reload of the ending save also returned control at the hideout. This was one story route, without exhaustive optional or postgame coverage.

The table audit examined 604 map entries. All 103 land and 60 water combinations with suitable terrain produced a visible encounter across 136 maps. Eight more water tables had no eligible tiles. The audit loaded art for 1,571 entries. These checks cover the active time period, with real gameplay and rendering exercised on a subset. The device test used a temporary demo save and matched the visible encounter to its battle, then verified normal launch and checkpoint retention.

### Running the regression

After building the ARM64 Mac version as above, run `python3 tests/replay.py` from `ios`. The harness builds a separate executable and prints the path of its temporary working directory. The story starts with an empty profile. The habitat audit runs on a copy of the resulting save. The test executable is never linked into the app.

The numeric route drives controller input, including tile navigation, with a boosted starter and later a level 100 Dialga, healing, move changes and extra Master Balls. Story flags are observed by the driver and set by the game. The log records each battle, the final capture, game clear, the return to the hideout and movement into the city. The audit checks terrain and loaded art independently of camera rendering.
