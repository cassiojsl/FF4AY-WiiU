"""Opens Cemu for a few seconds, and looks at the pictures its run left."""
import os
import sys
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, 'tools'))
import build
from bmp import Picture

RED, GREEN, BLUE, WHITE, BLACK = (255, 0, 0), (0, 255, 0), (0, 0, 255), (255, 255, 255), (0, 0, 0)


class DrawTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        sources = ['tests/draw_test.c', 'src/log.c'] + ['src/gx/%s.c' % n for n in ('draw', 'target', 'vertices')]
        cls.log, files = build.play(30, lambda log: 'draw: done' in log, build.build_test('draw_test', sources), pictures=True)
        cls.pictures = {name: Picture(path) for name, path in files.items()}

    def assertPixels(self, name, pixels):
        self.assertIn(name, self.pictures, self.log)
        for (x, y), color in pixels.items():
            seen = self.pictures[name].at(x, y)
            self.assertTrue(all(abs(a - b) <= 2 for a, b in zip(seen, color)), '%s (%d, %d): %s, not %s' % (name, x, y, seen, color))

    def test_place(self):
        self.assertPixels('quarter', {(159, 5): BLACK, (160, 0): RED, (639, 359): RED, (640, 100): BLACK, (300, 360): BLACK, (1200, 700): BLACK})

    def test_alpha(self):
        self.assertPixels('alpha', {(200, 100): (128, 0, 127), (900, 100): BLUE, (200, 500): GREEN, (900, 500): BLUE})

    def test_texture(self):
        self.assertPixels('texture', {(200, 100): RED, (1000, 100): GREEN, (200, 600): BLUE, (1000, 600): WHITE})
        self.assertPixels('texture', {(620, 350): (128, 0, 0), (660, 350): (0, 128, 0), (620, 370): (0, 0, 128), (660, 370): (128, 128, 128)})

    def test_nearest_wins(self):
        self.assertPixels('depth', {(200, 100): RED, (600, 100): RED, (1000, 100): GREEN, (200, 600): RED, (1000, 600): GREEN})

    def test_scissor(self):
        self.assertPixels('scissor', {(399, 360): BLACK, (400, 360): WHITE, (879, 360): WHITE, (880, 360): BLACK, (640, 179): BLACK, (640, 180): WHITE,
                                      (640, 539): WHITE, (640, 540): BLACK})

    def test_behind_the_eye(self):
        self.assertPixels('behind', {(640, 719): WHITE, (640, 400): WHITE, (165, 715): WHITE, (640, 340): BLACK, (170, 10): BLACK, (1110, 10): BLACK})

    def test_fog(self):
        self.assertPixels('fog', {(300, 360): (128, 0, 128), (1000, 100): BLUE, (1000, 600): RED})

    def test_wide(self):
        self.assertPixels('wide', {(0, 0): RED, (639, 359): RED, (640, 100): BLACK, (100, 360): BLACK})

    def test_copy(self):
        self.assertPixels('copied', {(100, 100): BLACK, (200, 100): BLUE, (639, 359): BLUE, (642, 100): GREEN, (300, 500): BLACK,
                                     (645, 365): WHITE, (695, 420): WHITE, (705, 430): RED, (1119, 719): RED, (1125, 700): BLACK})
        self.assertPixels('copied-wide', {(0, 0): BLUE, (639, 359): BLUE, (642, 100): GREEN, (645, 365): WHITE, (725, 430): RED, (1279, 719): RED})

    def test_two_copies_in_a_frame(self):
        self.assertPixels('copied-twice', {(100, 100): GREEN, (600, 700): GREEN, (660, 100): BLACK, (1200, 700): BLACK})

    def test_zoomed(self):
        self.assertNotIn('copy of', self.log)
        self.assertPixels('zoomed', {(0, 0): GREEN, (638, 719): GREEN, (641, 100): RED, (644, 100): BLACK, (1279, 719): BLACK})

    def test_soft(self):
        self.assertNotIn('soft copy of', self.log)
        row = [self.pictures['soft'].at(x, 360)[0] for x in range(632, 652)]
        self.assertGreater(max(row), 200, row)
        self.assertGreater(len(set(row)), 3, row)  # Not only black and white: in between, too.

    def test_clear(self):
        self.assertPixels('cleared', {(0, 0): GREEN, (1279, 719): GREEN, (640, 360): GREEN})


if __name__ == '__main__':
    unittest.main()
