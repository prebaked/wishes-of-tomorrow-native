"""Measure abrupt flashes across the connected northern and eastern routes."""
from pathlib import Path
from tempfile import TemporaryDirectory
import os
import shutil
import subprocess
import sys
from field import set_destination

ROOT = Path(__file__).resolve().parents[1]
START = 'wait 180\npress START\nwait 100\npress A\nwait 300\n'
CASES = [
    ('UP', 57, 35, 3, 59, 34),
    ('DOWN', 59, 12, 24, 57, 18),
    ('RIGHT', 59, 36, 8, 72, 26),
    ('LEFT', 72, 2, 12, 59, 26),
]


def crossing(profile, direction, number, x, y, target, offset):
    with TemporaryDirectory() as folder:
        home = Path(folder).resolve()
        fixture = home / 'tmp/WishesQA9'
        fixture.mkdir(parents=True)
        for ext in ('sav', 'rtc'):
            name = 'pokeemerald.' + ext
            shutil.copyfile(profile / name, fixture / name)
        save = fixture / 'pokeemerald.sav'
        set_destination(save, 0, number, x, y)
        original = save.read_bytes()
        script = START + f'hold {direction}\nwait {offset - 6}\n'
        for i in range(14):
            script += f'screenshot step{i}\ndump step{i}\nwait 1\n'
        script += f'release {direction}\nwait 20\n'
        (fixture / 'check.replay').write_text(script)
        subprocess.run([ROOT / 'macgame', 'battlecheck'], cwd=home, check=True,
                       env=dict(os.environ, HOME=str(home), WISHES_LIVE_WILD='0'), timeout=45)
        assert save.read_bytes() == original
        frames, maps = [], []
        for i in range(14):
            data = (fixture / f'step{i}.ppm').read_bytes()
            assert data.startswith(b'P6') and len(data) >= 240*160*3
            frames.append(data[-240*160*3:])
            facts = (fixture / f'step{i}.txt').read_text().splitlines()
            maps.append(next(f for f in facts if f.startswith('map=')))
        assert maps[0] == f'map=0.{number}' and maps[-1] == f'map=0.{target}', maps
        changes = [sum(abs(a-b) for a, b in zip(prev, cur))/len(cur)
                   for prev, cur in zip(frames, frames[1:])]
        # At constant speed, a one-frame jump and recovery produce two
        # adjacent large differences. Allow for particles and the map popup.
        median = sorted(changes)[len(changes)//2]
        assert median > 0 and max(changes) < 2*median, changes
        print(direction, 'passed', round(max(changes)/median, 2))


if __name__ == '__main__':
    for case in CASES:
        crossing(Path(sys.argv[1]).resolve(), *case)
