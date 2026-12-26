"""The way back to the Blue Planet, in Cemu: run tools/build.py first. The tests begin aboard the Lunar Whale of Part 2."""
import os
import re
import sys
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path[:0] = [os.path.join(ROOT, 'tools'), os.path.join(ROOT, 'tests')]
import shutil

import build
from test_dlc import QUICKLOAD, X, begin, press
from test_mods_play import RIGHT, play
from test_play_save import A, UP

SAVES = os.path.join(build.CEMU, 'saves-planet')
TO_THE_SHIP = [(0, RIGHT), (60, A), (180, RIGHT), (240, A), (360, RIGHT), (420, A), (540, RIGHT), (600, A)]  # A tile at a time.


def aboard():
    """(orders, frame): in front of the Crystal, asked. The story's own question opens at Yes, and no saved game is read."""
    orders, start = begin('crystals')
    orders = [o for o in orders if o != '%d pad %s 6' % (start - 140, UP)]
    return ['1 part2'] + orders + ['%d pad %s %d' % (start + at, b, n) for at, b, n in
                                   ((600, UP, 60), (700, A, 6), (1000, UP, 40), (1060, A, 6))] + ['%d shot asked' % (start + 1140)], start + 1160


def ship(first):
    return ['%d pad %s 6' % (first + at, b) for at, b in TO_THE_SHIP]


class PlanetTest(unittest.TestCase):
    def good(self, log):
        self.assertNotIn('panic', log)
        self.assertNotIn('planet: no slot', log)

    def test_there_and_back(self):
        orders, at = aboard()
        orders += ['%d pad %s 6' % (at, A), '%d pad %s 6' % (at + 60, A), '%d shot planet' % (at + 390)] + ship(at + 400) + ['%d shot moon' % (at + 1500)]
        log, pictures = play(orders, 'moon', 'blueplanet=1\n')
        self.good(log)
        self.assertIn('planet: to the Blue Planet, without a saved game of Part 1', log)
        self.assertIn('planet: back to the moon', log)
        self.assertGreater(len(pictures['moon'].colors()), 40)

    def test_saved_there(self):
        shutil.rmtree(SAVES, ignore_errors=True)
        orders, at = aboard()
        orders += ['%d pad %s 6' % (at, A), '%d pad %s 6' % (at + 60, A)] + press(at + 400, X, None, UP, UP, A, None, UP, A) + ['%d shot saved' % (at + 1000)]
        log, _ = play(orders, 'saved', 'blueplanet=1\n', SAVES)
        self.good(log)
        self.assertIn('savesus.bin written', log)
        log, pictures = play(QUICKLOAD + ['1690 shot loaded'] + ship(1700) + ['2800 shot moon'], 'moon', 'blueplanet=1\n', SAVES)
        self.good(log)
        self.assertIn('planet: back to the moon', log)

    def test_not_if_it_is_not_chosen(self):
        orders, at = aboard()
        log, _ = play(orders + ['%d pad %s 6' % (at, A), '%d pad %s 6' % (at + 60, A), '%d shot end' % (at + 400)], 'end', '')
        self.good(log)
        self.assertRegex(log, r'planet: a map of tale 10 made again')  # Aboard, by the test's own way.
        self.assertNotIn('planet: to', log)


if __name__ == '__main__':
    unittest.main()
