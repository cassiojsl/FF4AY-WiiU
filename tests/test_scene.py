"""The scenes, without the filter, in Cemu: run tools/build.py first. All their dots are equal, or they ripple when they move."""
import collections
import os
import shutil
import sys
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path[:0] = [os.path.join(ROOT, 'tools'), os.path.join(ROOT, 'tests')]
import build
from bmp import Picture
import test_settings_screen
from test_settings_screen import BLACK, OK, STORY

LEFT, RIGHT, DOWN, UP = '800', '400', '100', '200'
ON_THE_MAP = [(1600, DOWN, 30), (1632, LEFT, 60)]
# Its first talk is passed, and then there is room to the right.
IN_THE_VILLAGE = [(1600, DOWN, 30), (1640, LEFT, 42), (1700, UP, 4)] + [(t, OK, 6) for t in range(2030, 2370, 40)] + [(2410, DOWN, 8), (2430, RIGHT, 90)]


def walk(shape, moves, first):
    saves = os.path.join(build.CEMU, 'saves-scene')
    shutil.rmtree(saves, ignore_errors=True)
    shutil.copytree(STORY, saves)
    order = [(700, OK, 6), (900, OK, 6), (1100, OK, 6), (1300, OK, 6)] + moves
    log, files = build.play(50, lambda log: log.count('.bmp') == 3 or 'panic' in log, pictures=True, settings='widescreen=%d\nbilinear=0\n' % shape, saves=saves,
                            script='1 fast\n' + ''.join('%d pad %s %d\n' % o for o in order) + ''.join('%d shot %d\n' % (first + i, i) for i in range(3)))
    return log, [Picture(files[name]) for name in sorted(files)]


class SceneTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        test_settings_screen.make_story()

    def equal_dots(self, shape, first, last, moves=ON_THE_MAP, start=1645):
        log, pictures = walk(shape, moves, start)
        self.assertNotIn('panic', log)
        self.assertEqual(len(pictures), 3)
        self.assertTrue(pictures[0].data != pictures[2].data, 'nothing moves')
        for p in pictures:
            across = collections.Counter(x % 3 for y in range(2, 720, 9) for x in range(first + 1, last) if p.at(x, y) != p.at(x - 1, y))
            down = collections.Counter(y % 3 for x in range(first + 1, last, 9) for y in range(1, 720) if p.at(x, y) != p.at(x, y - 1))
            self.assertGreater(sum(across.values()), 1000)
            self.assertEqual((len(across), len(down)), (1, 1), (across, down))
        return pictures

    def test_wide(self):
        self.equal_dots(1, 0, 1280)

    def test_wide_village(self):  # Made in more than one go: what is ready is copied, and that drawn in the next.
        self.equal_dots(1, 0, 1280, IN_THE_VILLAGE, 2442)

    def test_narrow_village(self):
        self.equal_dots(0, 160, 1120, IN_THE_VILLAGE, 2442)

    def test_narrow(self):
        pictures = self.equal_dots(0, 160, 1120)
        self.assertEqual({p.at(x, y) for p in pictures for x in (*range(0, 160), *range(1120, 1280)) for y in range(0, 720, 7)}, {BLACK})


if __name__ == '__main__':
    unittest.main()
