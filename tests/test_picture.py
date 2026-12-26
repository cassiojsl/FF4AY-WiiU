"""Runs the game in Cemu and looks at what it shows, in 16:9 and in 4:3: run tools/build.py first."""
import os
import sys
import time
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, 'tools'))
import build
from bmp import Picture

SHOTS = '120 shot early\n300 shot middle\n600 shot late\n'
BLACK = (0, 0, 0)


def play(script, last, **options):
    log, files = build.play(60, lambda log: last in log or 'panic' in log, pictures=True, script=script, **options)
    return log, {name: Picture(path) for name, path in files.items()}


class PictureTest(unittest.TestCase):
    def assertClean(self, log):
        self.assertNotIn('panic', log)
        self.assertNotIn('gx:', log)

    def test_wide_by_default(self):
        log, pictures = play(SHOTS, 'late.bmp')
        self.assertClean(log)
        self.assertEqual(sorted(pictures), ['early', 'late', 'middle'], log)
        colors = {name: p.colors() for name, p in pictures.items()}
        for name in colors:
            self.assertGreater(len(colors[name]), 4, name)  # The makers' names, of few colors and without the filter.
        self.assertGreater(len({p.data for p in pictures.values()}), 1)
        self.assertTrue(any(p.at(x, y) != BLACK for p in pictures.values() for x in (10, 1270) for y in range(0, 720, 8)), 'bars at the sides')

    def test_narrow_if_asked(self):
        log, pictures = play('300 shot narrow\n', 'narrow.bmp', settings='widescreen=0\n')
        self.assertClean(log)
        p = pictures['narrow']
        self.assertGreater(len(p.colors()), 4)
        self.assertEqual({p.at(x, y) for x in [*range(0, 160, 7), *range(1120, 1280, 7)] for y in range(0, 720, 7)}, {BLACK})
        self.assertTrue(any(p.at(x, y) != BLACK for x in (165, 1115) for y in range(0, 720, 8)), 'narrower than 960')

    def test_no_strap_screen(self):
        with open(os.path.join(ROOT, 'config', 'replace.txt')) as replaced, open(os.path.join(build.BUILD, 'stubs.c')) as stubs:
            self.assertIn('fn_8001BE28\n', replaced.readlines())
            self.assertNotIn('fn_8001BE28', stubs.read())

    def test_bilinear_and_narrow(self):
        # On to a scene: the flight over the map.
        presses = ''.join('%d press 100 6\n' % f for f in (800, 950, *range(1102, 3700, 330)))
        log, pictures = play('1 fast\n' + presses + '3900 shot scene\n', 'scene.bmp', settings='widescreen=0\nbilinear=1\n')
        self.assertClean(log)
        p = pictures['scene']
        self.assertGreater(len(p.colors()), 64)
        self.assertEqual({p.at(x, y) for x in [*range(0, 160, 7), *range(1120, 1280, 7)] for y in range(0, 720, 7)}, {BLACK})
        # Sharp, a pixel of the game is two or three of ours, so three in a row seldom differ. The filter puts steps in between.
        rows = [[p.at(x, y) for x in range(200, 1080)] for y in range(500, 700, 9)]
        steps = sum(row[i - 1] != row[i] != row[i + 1] for row in rows for i in range(1, len(row) - 1)) / sum(map(len, rows))
        self.assertGreater(steps, 0.27, 'bilinear changes nothing')  # 0.12 without, 0.43 with.

    def test_leaves_in_the_middle_of_a_frame(self):
        asked = []

        def done(log):
            if 'script: quit' in log and not asked:
                asked.append(time.time())
            return 'log closed' in log or bool(asked) and time.time() > asked[0] + 5
        log = build.play(40, done, script='200 quit\n')
        self.assertTrue(asked, log)
        self.assertIn('log closed', log)
        self.assertNotIn('did not stop', log)


if __name__ == '__main__':
    unittest.main()
