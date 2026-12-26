"""What the port changes on the maps, played in Cemu: run tools/build.py first."""
import os
import re
import shutil
import sys
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path[:0] = [os.path.join(ROOT, 'tools'), os.path.join(ROOT, 'tests')]
import build
from bmp import Picture
from test_play_save import A, DOWN, LOAD, UP, X
B = '4000'
from test_play_sound import loudness
from test_dlc import QUICKLOAD, begin, press
from test_settings_screen import STORY, make_story

TOWN = os.path.join(build.CEMU, 'saves-town')

LEFT, RIGHT = '800', '400'
NOTE = re.compile(r'note: steps (\d+) battles (\d+) waiting (\d+) gauges (\d+) exp (\d+) shares (\d+)')


def make_town():
    """A quicksave of Porom's tale, in her town."""
    if os.path.isdir(TOWN):
        return
    orders, start = begin('porom')
    orders += ['%d pad %s 6' % (f, A) for f in range(start + 400, 5600, 50)] + press(5800, X, None, UP, UP, A, None, UP, A)
    log, _ = play(orders + ['6500 shot made'], 'made', '', TOWN, 60)
    if 'savesus.bin written' not in log:
        shutil.rmtree(TOWN, ignore_errors=True)
        raise AssertionError(log)


def copy(name, of=STORY):
    """A story saved, in a folder of its own. By itself, the one on the map of the world."""
    saves = os.path.join(build.CEMU, 'saves-' + name)
    shutil.rmtree(saves, ignore_errors=True)
    shutil.copytree(of, saves)
    return saves


def play(orders, last, settings, saves=None, seconds=50):
    log, files = build.play(seconds, lambda log: last + '.bmp' in log or 'panic' in log, pictures=True, settings=settings, saves=saves,
                            script='1 fast\n' + '\n'.join(sorted(orders, key=lambda o: int(o.split()[0]))) + '\n')
    return log, {n: Picture(p) for n, p in files.items()}


def walking(settings, frames=1200):
    """(steps, battles) of so many frames of walking to and fro."""
    orders = LOAD + ['1700 note'] + ['%d pad %s 45' % (t, (LEFT, RIGHT)[i % 2]) for i, t in enumerate(range(1710, 1700 + frames, 50))]
    log, _ = play(orders + ['%d note' % (1700 + frames), '%d shot walked' % (1705 + frames)], 'walked', settings, copy('walk'))
    if 'panic' in log:
        raise AssertionError(log)
    return tuple(map(int, NOTE.findall(log)[-1][:2]))


class MapsTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        make_story()
        make_town()

    def test_faster_walking(self):
        # Down from a door, across a bridge and through a gate, for a second and a half.
        steps = []
        for on, buttons in ((0, DOWN), (1, DOWN), (1, '%x' % (int(DOWN, 16) | int(B, 16)))):
            log, _ = play(QUICKLOAD + ['1700 note', '1700 pad %s 100' % buttons, '1790 note', '1800 shot walked'], 'walked', 'fastwalk=%d\n' % on, copy('walk', TOWN))
            self.assertNotIn('panic', log)
            steps.append(int(NOTE.findall(log)[-1][0]))
        self.assertGreater(steps[0], 4)
        self.assertGreater(steps[2], steps[0] * 1.25)  # Holding B, walks.
        self.assertGreater(steps[1], steps[2] * 1.4)   # Runs by itself.

    def test_no_random_battles(self):
        steps, battles = walking('encounters=none\n')
        self.assertGreater(steps, 40)
        self.assertEqual(battles, 0)

    def test_many_random_battles(self):
        steps, battles = walking('encounters=high\n')
        self.assertGreater(battles, 0)
        self.assertLess(steps, 30)  # It is in the battle from there on.

    def test_the_quicksave_stays(self):
        saves = copy('quickly')
        quick = LOAD + ['1700 pad %s 6' % X, '1800 pad %s 6' % UP, '1850 pad %s 6' % UP, '1900 pad %s 6' % A, '2000 pad %s 6' % UP, '2050 pad %s 6' % A]
        play(quick + ['2200 shot made'], 'made', 'keepquicksave=1\n', saves)
        title = ['700 pad %s 6' % A, '1000 shot title']
        load = title[:1] + ['900 pad %s 6' % A, '1100 pad %s 6' % UP, '1200 pad %s 6' % A, '1700 shot loaded']
        with open(os.path.join(saves, 'system.bin'), 'rb') as f:
            mark = f.read()[0xBA]
        self.assertTrue(mark)
        for keep in (1, 0):  # Kept, it is loaded twice. Forgotten at the second, as in the original.
            log, _ = play(load, 'loaded', 'keepquicksave=%d\n' % keep, saves)
            self.assertNotIn('panic', log)
            with open(os.path.join(saves, 'system.bin'), 'rb') as f:
                self.assertEqual(f.read()[0xBA], keep)


class StartTest(unittest.TestCase):
    def test_no_logos(self):
        shots = ['%d shot f%d' % (f, f) for f in (200, 300, 400)]
        titles = []
        for skip in (0, 1):
            log, pictures = play(shots, 'f400', 'skiplogos=%d\n' % skip)
            self.assertNotIn('panic', log)
            titles.append([len(pictures[n].colors()) for n in ('f200', 'f300', 'f400')])
        print(titles)

    def test_volume(self):
        sizes = []
        for volume in (100, 50, 0):
            log = build.play(45, lambda log: 'recorded' in log or 'panic' in log, settings='volume=%d\n' % volume, script='1 fast\n800 record 4\n')
            self.assertNotIn('panic', log)
            sounds = [sum(loudness(side)) for side in build.recording()]
            sizes.append(sum(sounds))
        self.assertGreater(sizes[0], 0)
        self.assertAlmostEqual(sizes[1] / sizes[0], 0.5, delta=0.05)
        self.assertEqual(sizes[2], 0)


if __name__ == '__main__':
    unittest.main()
