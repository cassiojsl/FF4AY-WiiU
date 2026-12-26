"""The party setup by Minus, in Cemu: run tools/build.py first."""
import os
import sys
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path[:0] = [os.path.join(ROOT, 'tools'), os.path.join(ROOT, 'tests')]
from test_auto import MINUS
from test_dlc import QUICKLOAD
from test_mods_play import TOWN, copy, make_town, play
from test_play_save import B, alike


class PartyTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        make_town()

    def test_opens_and_closes(self):
        orders = ['1690 join 80', '1700 shot before', '1710 pad %s 6' % MINUS, '1900 shot setup', '1910 pad %s 6' % MINUS, '2050 shot status', '2060 pad %s 6' % B, '2200 pad %s 6' % B, '2400 shot after']
        log, pictures = play(QUICKLOAD + orders, 'after', 'partyminus=1\npartystatus=1\n', copy('party', TOWN))
        self.assertNotIn('panic', log)
        self.assertIn('party: opens', log)
        self.assertLess(alike(pictures['before'], pictures['setup'])[0], 0.5)
        self.assertLess(alike(pictures['setup'], pictures['status'])[0], 0.9)
        self.assertGreater(alike(pictures['before'], pictures['after'])[0], 0.9)

    def test_no_one_to_bring_in(self):
        log, pictures = play(QUICKLOAD + ['1700 shot before', '1710 pad %s 6' % MINUS, '1900 shot after'], 'after', 'partyminus=1\n', copy('party', TOWN))
        self.assertIn('party: no one to bring in', log)
        self.assertGreater(alike(pictures['before'], pictures['after'])[0], 0.9)

    def test_not_if_it_is_not_chosen(self):
        log, pictures = play(QUICKLOAD + ['1700 shot before', '1710 pad %s 6' % MINUS, '1900 shot after'], 'after', '', copy('party', TOWN))
        self.assertNotIn('party:', log)
        self.assertGreater(alike(pictures['before'], pictures['after'])[0], 0.9)


if __name__ == '__main__':
    unittest.main()
