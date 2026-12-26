"""A saved game erased with Minus, in Cemu: run tools/build.py first."""
import os
import re
import sys
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path[:0] = [os.path.join(ROOT, 'tools'), os.path.join(ROOT, 'tests')]
from test_auto import MINUS
from test_mods_play import copy, play
from test_play_save import A, B, DOWN, LOAD, UP, X, alike
from test_settings_screen import make_story

SLOT = 0x3800
AT_THE_LIST = LOAD[:2]


class EraseTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        make_story()

    def two(self, name):
        """The story in the first slot and in the second, which share a file."""
        saves = copy(name)
        path = os.path.join(saves, 'save0.bin')
        with open(path, 'rb') as f:
            data = f.read()
        self.assertTrue(any(data[:SLOT]))
        with open(path, 'wb') as f:
            f.write(data[:SLOT] * 2)
        return saves, path, data[:SLOT]

    def test_only_after_yes(self):
        saves, path, slot = self.two('erase')
        # No, and B, leave it as it is.
        orders = AT_THE_LIST + ['1290 shot before', '1300 pad %s 6' % MINUS, '1390 shot asked', '1400 pad %s 6' % A, '1490 shot no',
                                '1500 pad %s 6' % MINUS, '1560 pad %s 6' % DOWN, '1600 pad %s 6' % B, '1690 shot back']
        log, pictures = play(orders, 'back', '', saves)
        self.assertNotIn('panic', log)
        self.assertNotIn('erase:', log)
        self.assertLess(alike(pictures['before'], pictures['asked'])[0], 0.95)
        for name in ('no', 'back'):
            self.assertGreater(alike(pictures['before'], pictures[name])[0], 0.99)
        with open(path, 'rb') as f:
            self.assertEqual(f.read(), slot * 2)

    def test_erased(self):
        saves, path, slot = self.two('erased')
        yes = AT_THE_LIST + ['1300 pad %s 6' % MINUS, '1360 pad %s 6' % DOWN, '1400 pad %s 6' % A]
        log, pictures = play(yes + ['1690 shot gone', '1700 pad %s 6' % MINUS, '1790 shot empty'], 'empty', '', saves)
        self.assertNotIn('panic', log)
        self.assertEqual(re.findall('erase: .*', log), ['erase: slot 1 erased'])
        self.assertGreater(alike(pictures['gone'], pictures['empty'])[0], 0.99)  # There is nothing to ask about.
        with open(path, 'rb') as f:
            self.assertEqual(f.read(), bytes(SLOT) + slot)
        log, again = play(AT_THE_LIST + ['1690 shot again'], 'again', '', saves)
        self.assertGreater(alike(pictures['gone'], again['again'])[0], 0.99)

    def test_from_the_list_to_save(self):
        saves, path, slot = self.two('erase-saving')
        orders = LOAD + ['1700 pad %s 6' % X, '1800 pad %s 6' % UP, '1860 pad %s 6' % A, '1990 shot list', '2000 pad %s 6' % MINUS, '2050 shot asked',
                         '2060 pad %s 6' % DOWN, '2100 pad %s 6' % A, '2250 shot gone']
        log, pictures = play(orders, 'gone', '', saves)
        self.assertNotIn('panic', log)
        self.assertEqual(len(re.findall('erase: slot . erased', log)), 1)
        with open(path, 'rb') as f:
            data = f.read()
        self.assertIn(data, (bytes(SLOT) + slot, slot + bytes(SLOT)))


if __name__ == '__main__':
    unittest.main()
