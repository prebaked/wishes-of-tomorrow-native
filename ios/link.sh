#!/bin/bash
set -e
cd game
clang -target arm64-apple-ios16.0 -isysroot "$(xcrun --sdk iphoneos --show-sdk-path)" -fobjc-arc -O2 -c ../History.m -o ../out/History.o
mkdir -p ../Wishes.app
clang -target arm64-apple-ios16.0 -isysroot "$(xcrun --sdk iphoneos --show-sdk-path)" -I../SDL2-2.32.10/include ../bridge.c ../WishesTrace.c ../scene.m ../out/History.o @../objs -Wl,-dead_strip -o ../Wishes.app/Wishes -framework UIKit -framework CoreAudio -framework AVFoundation -framework CoreMotion -framework GameController -framework Metal -framework QuartzCore -framework CoreGraphics -framework AudioToolbox -framework Foundation -framework OpenGLES -framework CoreHaptics -framework CoreBluetooth -framework CoreVideo -framework CoreMedia -framework AVFAudio -framework CoreFoundation "$@"
