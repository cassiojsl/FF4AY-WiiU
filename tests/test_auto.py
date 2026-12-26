"""Battles that go on by themselves, in Cemu: run tools/build.py first."""
import os
import re
import sys
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path[:0] = [os.path.join(ROOT, 'tools'), os.path.join(ROOT, 'tests')]
import build
from test_mods_play import LEFT, RIGHT, copy, play
from test_play_save import LOAD
from test_play_sound import LINE
from test_settings_screen import make_story

MINUS = '4'  # The GamePad's.
WALK = [(LEFT, RIGHT)[i % 2] for i in range(8)]
ATTACKS = re.compile(r'exp (\d+) shares \d+ attacks (\d+)')


class AutoTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        make_story()

    def fight(self, orders, last, settings=''):
        walk = ['%d pad %s 45' % (1710 + 50 * i, b) for i, b in enumerate(WALK)]
        log, pictures = play(LOAD + walk + orders, last, 'encounters=high\n' + settings, copy('auto'))
        self.assertNotIn('panic', log)
        self.assertEqual({(late, astray) for *_, late, astray in LINE.findall(log)}, {('0', '0')})
        return log, pictures

    def test_it_goes_on_to_the_end_but_not_to_the_next(self):
        orders = ['2350 pad %s 6' % MINUS, '2500 shot auto']
        walks = ['%d pad %s 45' % (t, (LEFT, RIGHT)[i % 2]) for i, t in enumerate(range(5200, 6600, 50))]
        a = ['%d pad 8000 4' % t for t in range(3700, 5200, 50)]  # Through what was won.
        log, _ = self.fight(orders + a + walks + ['5190 note', '6600 note', '6601 shot end'], 'end')
        self.assertIn('auto battle: on', log)
        first, second = [tuple(map(int, n)) for n in ATTACKS.findall(log)]
        self.assertGreater(first[0], 0)
        self.assertGreater(first[1], 2)
        self.assertEqual(second[1], 0)
        self.assertEqual(re.findall('auto battle: (.*)', log), ['on', 'off'])

    def test_minus_gives_the_commands_back(self):
        log, _ = self.fight(['2350 pad %s 6' % MINUS, '2450 pad %s 6' % MINUS, '2451 note', '3000 note', '3001 shot end'], 'end')
        self.assertEqual(re.findall('auto battle: (.*)', log), ['on', 'off'])
        self.assertEqual(ATTACKS.findall(log)[-1][1], '0')

    def test_not_if_it_is_not_chosen(self):
        log, _ = self.fight(['2350 pad %s 6' % MINUS, '2700 shot end'], 'end', 'autobattle=0\n')
        self.assertNotIn('auto battle:', log)


if __name__ == '__main__':
    unittest.main()
