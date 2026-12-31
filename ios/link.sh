#!/bin/bash
set -e
cd game
clang -target arm64-apple-ios16.0 -isysroot "$(xcrun --sdk iphoneos --show-sdk-path)" -fobjc-arc -O2 -c ../History.m -o ../out/History.o
mkdir -p ../Wishes.app
# Compile SDL's existing Metal backend with a presentation counter. Linking
# this object first leaves its uninstrumented archive member unselected.
metal=../SDL2-2.32.10/src/render/metal
grep -q 'presentDrawable:data.mtlbackbuffer' "$metal/SDL_render_metal.m"
sed '/presentDrawable:data.mtlbackbuffer/i\
        extern void wishes_watch_drawable(id<MTLDrawable>);\
        wishes_watch_drawable(data.mtlbackbuffer);
' "$metal/SDL_render_metal.m" > ../out/WishesMetal.m
clang -target arm64-apple-ios16.0 -isysroot "$(xcrun --sdk iphoneos --show-sdk-path)" \
    -fobjc-arc -O2 -I"$metal" -I../sdlbuild/include-config-release/SDL2 \
    -I../sdlbuild/include/SDL2 -I../SDL2-2.32.10/include \
    -c ../out/WishesMetal.m -o ../out/WishesMetal.o

clang -target arm64-apple-ios16.0 -isysroot "$(xcrun --sdk iphoneos --show-sdk-path)" -I../SDL2-2.32.10/include ../bridge.c ../WishesTrace.c ../scene.m ../out/WishesMetal.o ../out/History.o @../objs -Wl,-dead_strip -o ../Wishes.app/Wishes -framework UIKit -framework CoreAudio -framework AVFoundation -framework CoreMotion -framework GameController -framework Metal -framework QuartzCore -framework CoreGraphics -framework AudioToolbox -framework Foundation -framework OpenGLES -framework CoreHaptics -framework CoreBluetooth -framework CoreVideo -framework CoreMedia -framework AVFAudio -framework CoreFoundation "$@"
