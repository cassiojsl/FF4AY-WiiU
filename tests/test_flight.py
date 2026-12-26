"""The flight over the sea, the first scene in perspective, in Cemu: run tools/build.py first. Without the filter its far side must not sparkle."""
import os
import sys
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path[:0] = [os.path.join(ROOT, 'tools'), os.path.join(ROOT, 'tests')]
import build
from bmp import Picture
from walk import OPENING


def specks(picture, top, bottom):
    """The part of the pixels that stand out from those above and below: rows of dots that come and go when the scene moves."""
    found = total = 0
    for x in range(0, 1280, 5):
        column = [sum(picture.at(x, y)) for y in range(top, bottom)]
        for a, b, c in zip(column, column[1:], column[2:]):
            total += 1
            found += min(abs(b - a), abs(b - c)) > 60 and (b > a) == (b > c)
    return found / total


class FlightTest(unittest.TestCase):
    def test_far_sea_is_calm(self):
        script = '\n'.join(['1 fast', *OPENING[:12], '3800 shot sea']) + '\n'
        log, files = build.play(50, lambda log: 'sea.bmp' in log or 'panic' in log, pictures=True, script=script)
        self.assertIn('sea', files, log)
        sea = Picture(files['sea'])
        self.assertLess(specks(sea, 215, 330), 0.01)
        colors = {sea.at(x, y) for x in range(0, 1280, 7) for y in range(400, 700, 7)}
        self.assertGreater(len(colors), 10)  # There still is a sea.


if __name__ == '__main__':
    unittest.main()
