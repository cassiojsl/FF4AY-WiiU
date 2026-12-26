"""The minimap, in Cemu: run tools/build.py first."""
import os
import re
import sys
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path[:0] = [os.path.join(ROOT, 'tools'), os.path.join(ROOT, 'tests')]
from test_dlc import QUICKLOAD, X
from test_mods_play import LEFT, TOWN, copy, make_town, play
from test_play_save import B, DOWN

FRAME, OUT = (240, 230, 202), (64, 50, 36)
AREA = [(x, y) for x in range(1040, 1270) for y in range(10, 260)]


class MinimapTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        make_town()

    def shots(self, settings, orders=(), last='after'):
        log, pictures = play(QUICKLOAD + ['1700 shot before', '1710 pad %s 60' % DOWN, '1850 shot after'] + list(orders), last, settings, copy('minimap', TOWN))
        self.assertNotIn('panic', log)
        self.assertNotIn('gx:', log)
        return log, {n: [p.at(*at) for at in AREA] for n, p in pictures.items()}

    def test_shows_and_follows(self):
        log, seen = self.shots('minimap=1\n', ['1900 pad %s 6' % X, '2000 shot menu'], 'menu')
        self.assertRegex(log, r'minimap: map \d+, \d+ x \d+, \d+ of \d+ chests')
        for name in ('before', 'after'):
            self.assertGreater(seen[name].count(FRAME), 1500, name)
            self.assertGreater(seen[name].count(OUT), 500, name)
        self.assertGreater(sum(a != b for a, b in zip(seen['before'], seen['after'])), 1000)
        self.assertEqual(seen['menu'].count(FRAME), 0)  # Not over the menu.

    def test_not_if_it_is_not_chosen(self):
        log, seen = self.shots('')
        self.assertNotIn('minimap:', log)
        self.assertEqual(seen['after'].count(FRAME), 0)


if __name__ == '__main__':
    unittest.main()
