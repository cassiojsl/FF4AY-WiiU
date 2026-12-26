"""The port's own messages look like the game's windows: python -m unittest tests.test_window, in Cemu."""
import os
import sys
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path[:0] = [os.path.join(ROOT, 'tools'), os.path.join(ROOT, 'tests')]
import build

BLACK, WHITE, GREY, DARK, NAVY = (0, 0, 0), (0xf8,) * 3, (0xc8,) * 3, (0x20,) * 3, (0x25, 0x25, 0x77)
TV, DRC = 1280 * 720 * 4, 896 * 480 * 4


class Side:
    def __init__(self, data, across, high, pitch):
        self.data, self.across, self.high, self.pitch = data, across, high, pitch

    def at(self, x, y):
        return tuple(self.data[(y * self.pitch + x) * 4:][:3])

    def box(self):
        """Where the window is, by its frame through the middle of the screen."""
        x, y = [i for i in range(self.pitch) if self.at(i, self.high // 2) != BLACK], [i for i in range(self.high) if self.at(self.across // 2, i) != BLACK]
        return x[0], y[0], x[-1] + 1, y[-1] + 1

    def letters(self):
        """The box of what is as good as white inside the frame."""
        left, top, right, bottom = self.box()
        rows = {y: self.data[(y * self.pitch + left + 14) * 4:(y * self.pitch + right - 14) * 4:4] for y in range(top + 14, bottom - 14)}  # Red: the blue has little.
        rows = {y: [x for x, red in enumerate(row, left + 14) if red > 190] for y, row in rows.items() if max(row) > 190}
        return min(map(min, rows.values())), min(rows), max(map(max, rows.values())) + 1, max(rows) + 1


class WindowTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        path, cls.windows = build.build_test('window_test', ['tests/window_test.c', 'src/log.c', 'src/load/window.c', 'src/os/letters.c']), {}
        cls.log = build.play(25, lambda log: 'window: done' in log, path)
        for name in ('game', 'key', 'long', 'pixel', 'classic'):
            file = os.path.join(build.SD, 'ff4tay-window-%s.bin' % name)
            with open(file, 'rb') as f:
                data = f.read()
            os.remove(file)
            cls.windows[name] = Side(data[:TV], 1280, 720, 1280), Side(data[TV:], 854, 480, 896)
        file = os.path.join(build.SD, 'ff4tay-window-large.bin')
        with open(file, 'rb') as f:
            cls.large = Side(f.read(), 1920, 1080, 1920)
        os.remove(file)

    def test_frame_of_the_game(self):
        """The colors, three pixels each, are those measured in a window of the game at 720p."""
        tv = self.windows['key'][0]
        left, top, right, bottom = tv.box()
        y = 360
        self.assertEqual([tv.at(left + i, y) for i in range(12)], [c for c in (WHITE, GREY, DARK, NAVY) for _ in range(3)])
        self.assertEqual([tv.at(right - 12 + i, y) for i in range(12)], [c for c in (NAVY, WHITE, GREY, DARK) for _ in range(3)])
        self.assertEqual([tv.at(640, top + i) for i in range(12)], [c for c in (WHITE, GREY, DARK, NAVY) for _ in range(3)])
        self.assertEqual([tv.at(640, bottom - 12 + i) for i in range(12)], [c for c in (NAVY, WHITE, GREY, DARK) for _ in range(3)])
        self.assertEqual([tv.at(x, z) for x in (left, right - 1) for z in (top, bottom - 1)], [BLACK] * 4)  # Round corners.
        for z, wanted in ((top + 12, (0x3f, 0x3f, 0xd1)), (bottom - 13, (0x1d, 0x1d, 0x5d))):
            self.assertLess(max(abs(a - b) for a, b in zip(tv.at(left + 15, z), wanted)), 3)
        self.assertLessEqual(abs(left + right - 1280), 1)
        self.assertLessEqual(abs(top + bottom - 720), 1)

    def test_letters_as_large_as_the_games(self):
        left, _, right, _ = self.windows['game'][0].letters()
        self.assertLess(abs(right - left - 594), 8)

    def test_gamepad(self):
        """The same picture, two thirds as large, within the part of the memory that shows."""
        for name, (tv, drc) in self.windows.items():
            for ours, theirs in zip(drc.box(), tv.box()):
                self.assertLess(abs(ours - theirs / 1.5), 2, name)
            self.assertLessEqual(drc.box()[2], 854)
            for ours, theirs in zip(drc.letters(), tv.letters()):
                self.assertLess(abs(ours - theirs / 1.5), 4, name)

    def test_console_set_to_1080p(self):
        tv = self.windows['key'][0]
        for ours, theirs in list(zip(self.large.box(), tv.box())) + list(zip(self.large.letters(), tv.letters())):
            self.assertLess(abs(ours - theirs * 1.5), 4)
        x, y = tv.box()[0] + 60, 360
        self.assertLess(max(abs(a - b) for a, b in zip(self.large.at(x * 3 // 2, y * 3 // 2), tv.at(x, y))), 6)

    def test_stays_inside(self):
        for name, (tv, _) in self.windows.items():
            left, top, right, bottom = tv.box()
            self.assertTrue(20 < left and 20 < top and right < 1260 and bottom < 700, name)
            a, b, c, d = tv.letters()
            self.assertTrue(a >= left + 24 and b >= top + 15 and c <= right - 24 and d <= bottom - 15, name)

    def test_pixel_letters(self):
        smooth, pixel = (self.windows[n][0] for n in ('key', 'pixel'))
        self.assertNotEqual(smooth.data, pixel.data)
        self.assertNotIn(self.windows['classic'][0].data, (smooth.data, pixel.data))


if __name__ == '__main__':
    unittest.main()
