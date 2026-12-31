# iOS development overlay · build 29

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

## Build 29 · Script operands

The word reader and lookahead share one decoder. A null message still uses the script buffer, and speaker IDs still select their named entries when the executable starts at a multiple of 4 GiB. The native address test simulates that layout and checks unaligned input and pointer advancement.

## Build 28 · Native address handling

The ARM64 overlay now keeps full-width task callbacks, text sprite sources, Pokédex tilemaps, and channel pointers. Follower text choices are read at native stride. Event scripts use their original 32-bit offsets relative to native buffers. Record mixing uses its existing buffers and pads the final send block. Factory swap text fades read the interface palette directly.

Run `python3 tests/native_addresses.py` in the iOS folder after applying the patch. The test compiles focused functions with AddressSanitizer and UndefinedBehaviorSanitizer. Its packet checks cover partial and exact blocks. A live multiplayer session remains untested. Follow with the animation, field, and story suites.

## Build 27 · Move learning on ARM64

Delay tasks now retain the sprite index across frames. Summary, battle, and sprite preview callbacks look up the native sprite from the same array. This preserves the full address while leaving the animation delays and task layout unchanged.

After building the Mac test executable, run `python3 tests/animation_slots.py` from the iOS folder. It exercises the actual task queue for every species entry with a delayed front animation, including early cancellation and concurrent tasks. In a disposable battle, keep the move replacement screen open for several seconds before choosing a slot. Repeat and cancel. Both paths should return to battle.

## Build 26 · Furniture and edge smoothing

The interior model builder reads both layers of the original artwork. It checks the shape of each prop against the collision grid, restores the floor behind it, and models the tabletop, legs or curved rim together. Seats include a standing height for the player and other actors. Unrecognized art continues through the existing scenery pass.

The field renderer estimates coverage along short steps in a silhouette and retains straight runs. The field and battle display filter checks the diagonal and protects all eight neighbors of text. Simulation, pacing and save data are unchanged. Run ios/tests/furniture.py on the baked DramaticShape folder, then run the atmosphere and scaling tests.

## Build 25 · Smoother gameplay and depth ordering

Actors and visible encounters use the depth of an upright plane at each screen row. The scene baker uses the counter behavior flag and collision grid in both supported map formats. It keeps the counter inside its solid footprint so a clerk can occupy the tile behind it. Rebuild and verify the layout caches before packaging.

The angled camera samples adjacent ground colors near texel boundaries and smooths silhouettes after character drawing. A second pass reconstructs sloped edges at 480 × 320 for the angled field and battles. It protects the text layer from corner reconstruction and scales the result linearly for display. Menus and original camera output retain their native presentation. The simulation, input polling and audio clocks are unchanged.

From ios, run these checks against the assembled game to test the two map formats, the reported center, an actor between two surfaces and the display filter.

    (cd game && python3 ../tests/counters.py build/native64/DramaticShape)
    clang -std=c17 -O1 -fsanitize=address,undefined tests/occlusion.c -o /tmp/wishes-depth
    /tmp/wishes-depth
    python3 tests/scaling.py

## Build 24 · Raised scenery and adaptive battles

The angled camera now joins painted upper tiles with their bases for selected lamps, trees, structures, counters and furniture. The original map still controls movement, events and warps. Unrecognized shapes use the existing terrain renderer. To refresh scenery, run these commands in the game directory before packaging.

    python3 platform/dramatic_shape/world.py build/native64/DramaticShape
    python3 platform/dramatic_shape/verify_world.py build/native64/DramaticShape

On high-refresh iOS displays, battles can draw intermediate positions for moving sprites, affine transformations and scrolling backgrounds. Changes in sprite identity or graphics, large jumps, fades and transitions interrupt interpolation. Text, new artwork and palettes update on game ticks. The display can approach 119.46 presentations per second with sufficient headroom. The game still advances at approximately 59.73 Hz. Low Power Mode, heat and missed deadlines can suspend extra drawing. Check the diagnostic field shown for the rate measured by Metal.

### Build 24 regression checks

From the ios directory, use the patched platform sources to exercise sprite movement, identity changes, large jumps, affine motion and read-only sprite memory. Check the four scenery heights and the Shin-Tokyo deck in the packaged app.

    clang -std=c17 -O1 -fsanitize=address,undefined -Igame/platform tests/battle_motion.c -o /tmp/wishes-battle-motion
    /tmp/wishes-battle-motion
    python3 tests/scenery.py Wishes.app/DramaticShape

## Adaptive field rendering

Normal gameplay runs at the original 59.73 Hz. On a high-refresh iPhone, unlocked exploration in the angled view can present a second image between consecutive game frames. The renderer samples camera and actor positions, wildlife, precipitation, wind and water between ticks. This allows about 119.46 presentations per second on a 120 Hz screen. Input, audio mixing, encounter logic, save history and the clock still advance once per game frame.

Menus, transitions, locked scenes, fast-forward and the original camera retain their existing timing. Low Power Mode, thermal pressure and missed deadlines can suspend intermediate frames. The display request recovers automatically when conditions improve. The renderer skips interpolation across layout changes and large jumps.

The iOS link script builds an instrumented copy of the local SDL 2.32.10 Metal renderer in the output directory. Keep the SDL source tree and its generated Release headers alongside the static library. A Metal presentation handler counts drawables with a positive presentation time. The diagnostic log reports the game rate in `logic`, requested display rate in `request`, submitted frames per second in `submitted` and presented frames per second in `shown`. These values are averaged over about two seconds, so a sample can include a transition. The `extra` and `late` fields count intermediate presentations and missed opportunities in that interval.

For device timing tests, the `refreshcheck` launch argument runs the same disposable inputs as `battlecheck` with a visible window and real-time pacing. Both the replay and its autosaves stay under `tmp/WishesQA9`. Ordinary launches use the player's normal save and checkpoint history.

## Wildlife size in build 22

Decorative visitors use 75% of their previous scale. Shadows, glows, ripples and waterline clipping follow the smaller silhouettes. The player, story actors and encounter Pokémon retain their original sizes.

## Random wildlife in build 21

The angled view draws occasional visitors from 50 existing follower sheets. The 185 fixed placements from build 20 are gone. Each nearby area can stay quiet, host one visitor, or occasionally get a small group. Forests and parks are livelier than cities, caves and ruins. Indoor rooms, secret bases, enclosed trains, the station and a single-tile prototype remain quiet.

The game supplies the current map, terrain, local encounter tables, weather and lighting. Species preferences and activity weights live in `platform/field_habitats.h`. The renderer samples positions on the actual mesh, checks the path, then chooses a visit length and a starting point in the action. You might catch a flight in progress, a landing, or just a short rest. Spheal can slide on ice, and a nighttime Cleffa visit can become a small dance. No particular appearance is guaranteed.

The scheduler uses `arc4random_uniform` for each new visit and interval. It remembers both active and empty areas across nearby map connections. The field clock controls expiration, so leaving the camera still can reveal new activity. The decorations have no interactions, collisions, encounter slots, Pokédex effects or save data.

From the repository root run `python3 ios/tests/habitats.py game` after assembling and baking the game to validate map geometry and species coverage. The standalone atmosphere suite below exercises timing, movement, habitat rules, quiet intervals, clock rollover, window masks and clipping. Only the test harness uses a repeatable random source.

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
