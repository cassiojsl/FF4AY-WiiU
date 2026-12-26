"""Runs the game in Cemu until its main loop has gone on for ten seconds: run tools/build.py first."""
import os
import re
import sys
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path[:0] = [os.path.join(ROOT, 'tools'), os.path.join(ROOT, 'tests')]
import build
from bmp import Picture


def last_frame(log):
    return max(map(int, re.findall(r'^frame (\d+), cpu', log, re.M)), default=0)


class BootTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.log = build.play(90, lambda log: last_frame(log) >= 600 or 'panic' in log)

    def test_reaches_main_loop(self):
        self.assertGreaterEqual(last_frame(self.log), 600)

    def test_full_height_picture(self):
        self.assertIn('TVFORMAT=ProgressiveMode', self.log)

    def test_no_crash(self):
        self.assertNotIn('panic', self.log)

    def test_picture_in_the_fast_memory(self):
        self.assertNotIn('no fast memory', self.log)
        self.assertRegex(self.log, r'(?m)^time [\d.]+ ms a frame: ')

    def test_only_says_it_is_loading(self):
        # Before the title, the same words all along: the original spoke of the Wii's memory while it looked at the saves.
        frames = range(300, 460, 6)
        log, files = build.play(40, lambda log: 'b%d.bmp' % frames[-1] in log or 'panic' in log, pictures=True, script='1 fast\n' + ''.join('%d shot b%d\n' % (f, f) for f in frames))
        lefts = []
        for f in frames:
            p = Picture(files['b%d' % f])
            if p.at(640, 420)[2] > 2 * p.at(640, 420)[0]:  # The window is there.
                lefts.append(min((x for x in range(400, 880) for y in range(340, 380, 2) if min(p.at(x, y)) > 200), default=0))
        print(lefts)
        self.assertGreater(len(lefts), 4)
        self.assertLessEqual(max(lefts) - min(lefts), 2)

    def test_the_other_memory(self):
        log = build.play(40, lambda log: last_frame(log) >= 420 or 'panic' in log, script='1 fast\n200 slow\n300 quick\n')
        self.assertIn('the picture is in the slow memory', log)
        self.assertIn('the picture is in the fast memory', log)
        self.assertGreaterEqual(last_frame(log), 420, log)
        self.assertNotIn('panic', log)


if __name__ == '__main__':
    unittest.main()
