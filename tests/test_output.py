"""The sound's way out, without the game. Opens Cemu for a few seconds, in silence."""
import math
import os
import re
import struct
import sys
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, 'tools'))
import build


class OutputTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        path = build.build_test('output_test', ['tests/output_test.c', 'src/log.c', 'src/sound/output.c', 'src/sound/record.c'])
        cls.log = build.play(40, lambda log: 'output: done' in log, path)
        cls.sound = build.recording()

    def number(self, pattern):
        found = re.search(pattern + r' ([\d.]+)', self.log)
        self.assertTrue(found, self.log)
        return float(found[1])

    def test_ends(self):
        self.assertIn('output: done', self.log)
        self.assertNotIn('panic', self.log)
        self.assertEqual(self.number('closed,'), 0)

    def test_pace(self):
        self.assertAlmostEqual(self.number('pace'), 1000 / 3, delta=4)
        self.assertEqual(self.number('late'), 0)

    def test_pause(self):
        self.assertEqual(self.number('in the pause'), 0)
        self.assertGreater(self.number('after it'), 400)

    def test_tone(self):
        # The last recording: from the pause on, still the same wave.
        left, right = self.sound
        self.assertEqual(len(left), 32000)
        step = 10000 * 2 * math.pi * 440 / 32000
        self.assertLess(max(abs(b - a) for a, b in zip(left, left[1:])), step + 3)
        self.assertTrue(all(abs(math.hypot(a, b) - 10000) < 4 for a, b in zip(left, right)))


if __name__ == '__main__':
    unittest.main()
