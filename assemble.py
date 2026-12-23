"""Build a disposable source tree from two pinned Git snapshots."""
import argparse
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import sys

ROOT = Path(__file__).resolve().parent
NATIVE = ('uehlbran/pokeemerald-expansion-native', 'bb3fd057061cdd7e6a9e79b76abb41924ee44ecc')
WISHES = ('jmaloney95/Wishes-Game', '43d3b2a2522269fb26d0cba5716a0c78bf4eff5f')

def export(pin, local, dest, temp):
    name, rev = pin
    if local:
        repo = local.resolve()
    else:
        repo = temp / name.split('/')[1]
        subprocess.run(['git','init','-q',repo],check=True)
        subprocess.run(['git','-C',repo,'fetch','--depth=1',
                        'https://github.com/'+name+'.git',rev],check=True)
    dest.mkdir()
    with subprocess.Popen(['git','-C',repo,'archive',rev],stdout=subprocess.PIPE) as proc:
        subprocess.run(['tar','-xf','-','-C',dest],stdin=proc.stdout,check=True)
        if proc.wait():
            raise SystemExit('Cannot export '+rev)

def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument('--native',type=Path,help='existing native Git repository')
    cli.add_argument('--wishes',type=Path,help='existing Wishes Git repository')
    cli.add_argument('--out',type=Path,default=ROOT/'game')
    args = cli.parse_args()
    out = args.out.resolve()
    if out.exists():
        cli.error('choose a new destination')
    manifest = json.loads((ROOT/'sources.json').read_text())
    with tempfile.TemporaryDirectory(dir=out.parent) as tmp:
        temp = Path(tmp)
        game, wishes = temp/'game', temp/'wishes'
        export(NATIVE,args.native,game,temp)
        export(WISHES,args.wishes,wishes,temp)
        for name in manifest['remove']:
            (game/name).unlink()
        for name in manifest['wishes']:
            target = game/name
            target.parent.mkdir(parents=True,exist_ok=True)
            shutil.copy2(wishes/name,target)
        for name in ['CREDITS.md','EXTRACTED_ASSETS_CREDITS.md','README.md']:
            shutil.copy2(wishes/name,game/('WISHES_'+name))
        subprocess.run(['git','apply','--unidiff-zero','--whitespace=nowarn',ROOT/'changes.patch'],cwd=game,env=dict(os.environ,GIT_CEILING_DIRECTORIES=str(temp)),check=True)
        for name in ['platform','tools']:
            shutil.copytree(ROOT/name,game/name,dirs_exist_ok=True,ignore=shutil.ignore_patterns('__pycache__'))
        (game/".histignore").touch()
        subprocess.run([sys.executable, ROOT/"wild/install.py",game],check=True)
        game.rename(out)
    print('Assembled',out)

if __name__ == '__main__':
    main()
