#!/bin/bash
set -euo pipefail
cd "${1:-game}"
: "${SDL2_FRAMEWORK:?Set SDL2_FRAMEWORK to the path of the SDL2.framework directory}"
mkdir -p build/native64/data build/native64/sound/songs/midi
export ZIG_GLOBAL_CACHE_DIR="${ZIG_GLOBAL_CACHE_DIR:-$PWD/build/zig-cache}"
lipo -verify_arch x86_64 "$SDL2_FRAMEWORK/SDL2"
cp "$SDL2_FRAMEWORK/SDL2" build/SDL2-2.0.0.dylib
chmod u+w build/SDL2-2.0.0.dylib
install_name_tool -id @rpath/SDL2-2.0.0.dylib build/SDL2-2.0.0.dylib
codesign --force --sign - build/SDL2-2.0.0.dylib
cp build/SDL2-2.0.0.dylib build/libSDL2-2.0.0.dylib
gmake -C tools/aif2pcm
gmake -f Makefile.native BITS=64 -j"${JOBS:-6}" native
scene=build/native64/DramaticShape
python3 platform/dramatic_shape/build_maps.py --world "$scene"
python3 platform/dramatic_shape/scene_bake.py "$scene"
python3 platform/dramatic_shape/world.py "$scene"
python3 platform/dramatic_shape/verify_world.py "$scene"
