# Build an isolated arm64 host test of the iOS game logic and data.
from pathlib import Path
import sys,subprocess as sp
p=Path('build.py').read_text().replace("arm64-apple-ios16.0","arm64-apple-macos13").replace("sdk iphoneos","sdk macosx").replace("../out/","../mac/").replace("../objs","../macobjs").replace(' -w -O1',' -Dmain=SDL_main -w -O1')
Path('macbuild.py').write_text(p)
sp.run([sys.executable,'macbuild.py'],check=True)
src=Path('bridge.c').read_text().replace('return SDL_UIKitRunApp(argc,argv,play);','wishes_trace_start("Diagnostics","mac"); return play(argc,argv);').replace('chdir(dir);','/* independent working directory */').replace('SDL_GetBasePath()', 'SDL_strdup("./")')
Path('macbridge.c').write_text(src+'''
void wishes_sync_drawable(SDL_Renderer *r) {}
void wishes_rotation_check(SDL_Renderer *r,int w,int h, SDL_Rect rect) {}
''')
sp.run('cd game && clang -fobjc-arc -O2 -c ../History.m -o ../mac/History.o && clang -framework Foundation ../mac/History.o -target arm64-apple-macos13 -I../SDL2-2.32.10/include ../macbridge.c ../WishesTrace.c @../macobjs -Wl,-no_fixup_chains -Wl,-dead_strip -Lbuild -lSDL2-2.0.0 -Wl,-rpath,$PWD/build -o ../macgame',shell=True,check=True)
