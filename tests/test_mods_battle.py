"""The changes to battles, played in Cemu: run tools/build.py first. Each by itself is in tests/test_mods.py."""
import os
import sys
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path[:0] = [os.path.join(ROOT, 'tools'), os.path.join(ROOT, 'tests')]
import build
from test_mods_play import LEFT, NOTE, RIGHT, copy, play
from test_play_save import A, LOAD
from test_settings_screen import make_story
from walk import TO_THE_MAP, walk


def notes(log):
    if 'panic' in log:
        raise AssertionError(log)
    return [dict(zip(('steps', 'battles', 'waiting', 'gauges', 'exp', 'shares'), map(int, n))) for n in NOTE.findall(log)]


class BattleTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        make_story()

    def fight(self, settings, more=()):
        """The notes of 400 frames in which no one touches the menu of commands, and then of what comes in more."""
        orders = LOAD + ['%d pad %s 45' % (t, (LEFT, RIGHT)[i % 2]) for i, t in enumerate(range(1710, 2110, 50))]
        orders += ['2700 note', '3100 note'] + list(more) + ['3900 note', '3905 shot fought']
        return notes(play(orders, 'fought', 'encounters=high\n' + settings, copy('fight'))[0])[1:]

    def test_time_stops(self):
        attack = ['3110 pad %s 6' % LEFT] + ['%d pad %s 6' % (t, A) for t in range(3150, 3800, 40)]  # Walking left it on Band.
        idle, after = self.fight('ctb=1\n', attack)
        self.assertGreater(idle['waiting'], 300)
        self.assertEqual(idle['gauges'], 0)
        self.assertLess(after['waiting'], idle['waiting'] * 1.8)  # Once a command is given, it goes on: the menu is not open all the time.

    def test_time_goes_on(self):
        idle, _ = self.fight('ctb=0\n')
        self.assertGreater(idle['waiting'], 300)
        self.assertGreater(idle['gauges'], 0)


if __name__ == '__main__':
    unittest.main()
