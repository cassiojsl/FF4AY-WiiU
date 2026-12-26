"""The windows at the bottom of a battle reach the edges of the picture, in Cemu: run tools/build.py first."""
import os
import sys
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path[:0] = [os.path.join(ROOT, 'tools'), os.path.join(ROOT, 'tests')]
from test_mods_play import LEFT, NOTE, RIGHT, copy, play
from test_play_save import LOAD
from test_settings_screen import make_story

WALK = ['%d pad %s 45' % (1710 + 50 * i, (LEFT, RIGHT)[i % 2]) for i in range(8)]


class BattleWindowsTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        make_story()

    def battle(self, wide, bar):
        settings = 'encounters=high\nwidescreen=%d\nbattlebar=%s\n' % (wide, bar)
        for _ in range(3):  # Whether enemies come is drawn by lot, and now and then none did.
            log, pictures = play(LOAD + WALK + ['2590 note', '2600 shot battle'], 'battle', settings, copy('windows'))
            self.assertNotIn('panic', log)
            if int(NOTE.findall(log)[-1][1]):
                return pictures['battle']
        self.fail('no battle in three walks')

    def test_wide(self):
        extended, original = self.battle(1, 'Extended'), self.battle(1, 'Original')
        for x, y in [(x, y) for x in (12, 1267) for y in range(480, 700, 20)]:
            r, g, b = extended.at(x, y)
            self.assertGreater(b, r + 30, (x, y))  # The blue of a window.
            self.assertEqual(original.at(x, y), (0, 0, 0))
        below = [x for x in range(20, 1260, 8) if extended.at(x, 706)[2] > extended.at(x, 706)[0] + 30]
        self.assertGreater(len(below), 1240 / 8 * 0.85)  # All but the frames between one window and the next.
        for x in (4, 1275):  # The frame.
            self.assertGreater(min(extended.at(x, 600)), 60, x)

    def test_what_is_written_uses_the_room(self):
        # The enemies' names and the last gauge, from the edge of the screen: the original's margin is 84 pixels more.
        for bar, first, last, top in (('Extended', (20, 50), (1230, 1265), 478), ('Original', (75, 115), (1160, 1185), 466)):
            battle = self.battle(1, bar)
            white = lambda x, rows: any(min(battle.at(x, y)) > 150 for y in rows)
            names = [x for x in range(16 if bar == 'Extended' else 92, 200) if white(x, range(470, 510))]
            gauge = [x for x in range(1000, 1268 if bar == 'Extended' else 1184) if white(x, range(560, 600))]
            self.assertTrue(first[0] <= names[0] <= first[1], (bar, names[0]))
            self.assertTrue(last[0] <= gauge[-1] <= last[1], (bar, gauge[-1]))
            rows = [y for y in range(466, 520) if any(min(battle.at(x, y)) > 150 for x in range(names[0], names[0] + 60))]
            self.assertTrue(top <= rows[0] <= top + 14, (bar, rows[0]))

    def test_four_by_three_is_as_it_was(self):
        battle = self.battle(0, 'Extended')
        for x, y in [(x, y) for x in (165, 1114) for y in range(480, 700, 20)] + [(x, 712) for x in range(180, 1100, 40)]:
            self.assertEqual(battle.at(x, y), (0, 0, 0))


if __name__ == '__main__':
    unittest.main()
