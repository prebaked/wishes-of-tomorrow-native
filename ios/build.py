import os, subprocess as sp, pathlib, concurrent.futures as cf
P=pathlib.Path
os.chdir('game')
flags='-target arm64-apple-ios16.0 -isysroot '+sp.getoutput('xcrun --sdk iphoneos --show-sdk-path')+' -w -O1 -include '+str(P('../ios.h').resolve())
objs=[]
def run(a):
 obj,cmd,wd=a
 output = P(obj)
 if obj.startswith('../out/p/'):
  sources = [P('platform') / obj[9:-2], P('../ios.h')]
  if obj.endswith(('/north_scene.c.o','/voxel_actor.c.o','/diorama_actor.c.o')):
   sources.extend([P('platform/voxel_actor.h'), P('platform/diorama.h')])
  if obj.endswith(('/north_scene.c.o','/solid_world.c.o')):
   sources.append(P('platform/solid_world.h'))
  if obj.endswith('/north_scene.c.o'):
   sources.extend(P('platform').glob('field_*.h'))
   sources.extend([P('platform/atmosphere.h'), P('platform/voxel_actor.h'),
                   P('platform/ambient_species.h'), P('platform/ambient_art.h'), P('platform/ambient_map.h')])
 elif '/macho/' in obj:
  sources = [P('../fix.py'), P('build/native64') / obj[13:]]
 else:
  sources = [P(obj[7:-2]+'.c'), P('../ios.h')]
  if sources[0] == P('src/field_camera.c'):
   sources.extend([P('platform/atmosphere.h'), P('platform/voxel_actor.h'),
                   P('platform/ambient_species.h'), P('platform/ambient_art.h'), P('platform/ambient_map.h')])
  if sources[0] == P('src/wild_encounter.c'):
   sources.append(P('src/visible.h'))
  if sources[0].exists() and 'WindowAttribute(' in sources[0].read_text(errors='replace'):
   sources.append(P('include/window.h'))
 if output.exists() and all(src.exists() and output.stat().st_mtime > src.stat().st_mtime for src in sources):
  return True
 P(obj).parent.mkdir(exist_ok=True,parents=True)
 with open(obj+'.log','w') as out:
  if sp.call(['bash','-eo','pipefail','-c',cmd],cwd=wd,stdout=out,stderr=sp.STDOUT):
   print('FAIL',obj,flush=True)
   return False
 return True
jobs=[]
for line in open('../plat'):
 if ' -c ' not in line or not line.startswith('cc '):continue
 f=line.split(' -c ')[1].split()[0]
 obj='../out/p/'+f+'.o'
 cmds=line.split(' -c ')[0].replace('-m64','').replace('-arch x86_64 -mmacosx-version-min=13.0',flags).replace('-I/opt/homebrew/include -I/opt/homebrew/include/SDL2','-I../../SDL2-2.32.10/include').replace('-Werror','')
 jobs.append((obj,cmds+' -c '+f+' -o ../'+obj,'platform'))
 objs.append(obj)
for f in next(x for x in open('../dry') if 'zig cc -target' in x).split():
 if not f.startswith('build/native64/') or not f.endswith('.o'):continue
 obj='../out/'+f[15:]
 objs.append(obj)
 if '/macho/' in f:
  cmd='python3 -I platform/build_glue/elf_to_flat.py --target macho-x86_64 --symbols build/native64/macho/absolute_symbols.txt --output '+obj+'.s '+f.replace('/macho/','/')+' && python3 ../fix.py '+obj+'.s && clang '+flags.split(' -include')[0]+' -c '+obj+'.s -o '+obj
 else:
  src=f[15:-2]+'.c'
  cmd=f'clang -E {flags} -funsigned-char -iquote include -iquote . -DMODERN=1 -DPLATFORM_NATIVE=1 -DTESTING=0 -DEMERALD -std=gnu17 {src} | tools/preproc/preproc -i -g build/assets-native {src} charmap.txt | sed -f platform/build_glue/c_filter.sed | clang {flags.split(" -include")[0]} -funsigned-char -std=gnu17 -Wno-error=incompatible-function-pointer-types -c -x c -o {obj} -'
 jobs.append((obj,cmd,'.'))
P('../objs').write_text('\n'.join(objs))
with cf.ThreadPoolExecutor(8) as pool:
 results = list(pool.map(run,jobs))
if not all(results):
 raise SystemExit("See the failed objects’ .log files in out/")
