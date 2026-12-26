"""The music of the world after a battle, in Cemu: run tools/build.py first."""
import os
import re
import sys
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path[:0] = [os.path.join(ROOT, 'tools'), os.path.join(ROOT, 'tests')]
from test_auto import MINUS, WALK
from test_mods_play import copy, play
from test_play_save import LOAD
from test_settings_screen import make_story

WAS = re.compile(r'music: track (\d+) was at (\d+), starts at (\d+)')


class ResumeTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        make_story()

    def test_after_a_battle(self):
        walk = ['%d pad %s 45' % (1710 + 50 * i, b) for i, b in enumerate(WALK)]
        orders = LOAD + walk + ['2350 pad %s 6' % MINUS] + ['%d pad 8000 4' % t for t in range(3700, 5200, 50)] + ['5300 shot end']
        for on in (0, 1):
            log, _ = play(orders, 'end', 'encounters=high\nresumemusic=%d\n' % on, copy('resume'))
            self.assertNotIn('panic', log)
            found = WAS.findall(log)
            self.assertTrue(found, log)
            _, was, now = map(int, found[0])
            self.assertGreater(was, now + 100)
            there = re.findall(r'music: at (\d+)', log)
            self.assertEqual(len(there), on)
            if on:
                self.assertIn(int(there[0]), range(was, was + 2000))


if __name__ == '__main__':
    unittest.main()
