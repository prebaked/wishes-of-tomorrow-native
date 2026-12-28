# iOS development overlay · build 11

Source checkpoint before the wider encounter work. This snapshot targets the assembly at cb7845f. The root build describes the pinned dependencies. The artwork, generated assets, game, SDL, signatures, device configuration and profiles stay local. The upstream licenses and credits in the root README apply.

Use a separate working copy for iOS. Complete the root Mac build and copy the resulting game directory into this directory as game. Inside ios/game use `patch -p1 < ../native.patch`, then `bash ../events.sh` to refresh the event script object for the wider trainer pointers. The dry and plat files are filtered build inputs with the object order and platform compile commands. Keep the generated native data, preprocessor and DramaticShape directory.

Unpack SDL 2.32.10 into ios/SDL2-2.32.10 and apply sdl.patch there with patch -p1. Build its static iOS library with CMake and Xcode targeting arm64 and place libSDL2.a under sdlbuild/Release-iphoneos. Run these from ios with your own signing configuration, Wishes.mobileprovision and Icons.xcassets containing AppIcon.

    export PRODUCT_BUNDLE_IDENTIFIER=your.app.id DEVELOPMENT_TEAM=yourTeam
    python3 build.py && bash static.sh && python3 package.py
    cp save.replay continue.replay Wishes.app/
    codesign -f -s "$SIGNING_IDENTITY" --entitlements sign.plist Wishes.app
    codesign --verify --strict --deep Wishes.app

Export player data before any upgrade. Sign with the same identity and install over the same app. Never uninstall as a recovery step. Use the D-pad, A and B or touch for the checkpoint picker. The game uses a controller. LB plus B switches encounter modes, LB plus X switches voxels and LB plus Y changes camera. The visible wild preview is limited to Melting Mile in this snapshot. The local recorder rotates four files under Documents/Diagnostics. Set DEVICE_ID and PRODUCT_BUNDLE_IDENTIFIER to use collect-wishes.py.

For isolated ARM64 Mac replays install a native SDL2 dylib in game/build and run python3 mac-check.py. The battlecheck argument uses the temporary profile under HOME/tmp/WishesQA9 containing check.replay and a disposable save plus clock. Set HOME to a private test directory. The default replay stream is deterministic. WISHES_LIVE_WILD=1 exercises live generation. This checkpoint preserves known faults, including a snow animation crash. It is not a qualified final release.
