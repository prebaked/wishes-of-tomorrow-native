# iOS development overlay · build 13

The pre-change source is on ios/xd-build11-snapshot. This snapshot targets the assembly at cb7845f. The root build describes the pinned dependencies. The artwork, generated assets, game, SDL, signatures, device configuration and profiles stay local. The upstream licenses and credits in the root README apply.

Use a separate working copy for iOS. Complete the root Mac build and copy the resulting game directory into this directory as game. Inside ios/game use `patch -p1 < ../native.patch`, then `bash ../events.sh` to refresh the event script object for the wider trainer pointers. The dry and plat files are filtered build inputs with the object order and platform compile commands. Keep the generated native data, preprocessor and DramaticShape directory.

Unpack SDL 2.32.10 into ios/SDL2-2.32.10 and apply sdl.patch there with patch -p1. Build its static iOS library with CMake and Xcode targeting arm64 and place libSDL2.a under sdlbuild/Release-iphoneos. Run these from ios with your own signing configuration, Wishes.mobileprovision and Icons.xcassets containing AppIcon.

    export PRODUCT_BUNDLE_IDENTIFIER=your.app.id DEVELOPMENT_TEAM=yourTeam
    python3 build.py && bash static.sh && python3 package.py
    cp save.replay continue.replay Wishes.app/
    codesign -f -s "$SIGNING_IDENTITY" --entitlements sign.plist Wishes.app
    codesign --verify --strict --deep Wishes.app

Export player data before any upgrade. Sign with the same identity and install over the same app. Never uninstall as a recovery step. Use the D-pad, A and B or touch for the checkpoint picker. The game uses a controller. LB plus B switches encounter modes, LB plus X switches voxels and LB plus Y changes camera. Visible encounters follow local land and Surf tables with one roaming individual and at least 32 exploration steps between rolls during a visit. Encounters retain the engine’s own rarity, abilities, Repel and double-battle handling. Special encounters keep their own triggers. The local recorder rotates four files under Documents/Diagnostics. Set DEVICE_ID and PRODUCT_BUNDLE_IDENTIFIER to use collect-wishes.py.

For isolated ARM64 Mac replays install a native SDL2 dylib in game/build and run python3 mac-check.py. The battlecheck argument uses the temporary profile under HOME/tmp/WishesQA9 containing check.replay and a disposable save plus clock. Set HOME to a private test directory. The default replay stream is deterministic. WISHES_LIVE_WILD=1 exercises live generation.

## Build 13 validation

The fixes cover weather and fainting, party selection, field effects and travel, capture and naming, Hall of Fame, reset after credits and reloading maps with no NPCs.

An isolated ARM64 run passed from New Game through the final capture, credits, Continue at the Rebel Hideout and movement in Shin-Tokyo. The run used test-only team boosts, healing and capture supplies. It recorded 58 battles, including nine losses and a capture. An independent reload of the ending save also returned control at the hideout. This was one story route, without exhaustive optional or postgame coverage.

The table audit examined 604 map entries. All 103 land and 60 water combinations with suitable terrain produced a visible encounter across 136 maps. Eight more water tables had no eligible tiles. The audit loaded art for 1,571 entries. These checks cover the active time period, with real gameplay and rendering exercised on a subset. The device test used a temporary demo save and matched the visible encounter to its battle, then verified normal launch and checkpoint retention.

### Running the regression

After building the ARM64 Mac version as above, run `python3 tests/replay.py` from `ios`. The harness builds a separate executable and prints the path of its temporary working directory. The story starts with an empty profile. The habitat audit runs on a copy of the resulting save. The test executable is never linked into the app.

The numeric route drives controller input, including tile navigation, with a boosted starter and later a level 100 Dialga, healing, move changes and extra Master Balls. Story flags are observed by the driver and set by the game. The log records each battle, the final capture, game clear, the return to the hideout and movement into the city. The audit checks terrain and loaded art independently of camera rendering.
