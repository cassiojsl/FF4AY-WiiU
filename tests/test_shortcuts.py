"""The sticks pressed in, played in Cemu: R for random battles, L for walking faster. Run tools/build.py first."""
import os
import re
import sys
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path[:0] = [os.path.join(ROOT, 'tools'), os.path.join(ROOT, 'tests')]
import build
from test_mods_play import B, DOWN, LEFT, LOAD, QUICKLOAD, RIGHT, TOWN, X, copy, make_story, make_town, play

L3, R3 = '40000', '20000'
CHANGE = re.compile(r'(encounters|fastwalk): (\w+)')


def blue(picture):
    """How much of the place of the notice is a window's blue. That of the sea has more green."""
    return sum(80 < b < 215 and b > 2 * g for r, g, b in (picture.at(x, y) for x in range(500, 780, 4) for y in range(24, 96, 4)))


class ShortcutsTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        make_story()
        make_town()

    def test_on_the_world(self):
        # Each press is told of and kept; what was High comes back as High.
        orders = LOAD + ['1690 shot before', '1700 pad %s 6' % R3, '1730 shot none', '1900 shot gone', '1910 pad %s 6' % R3, '1940 shot high',
                         '1950 pad %s 6' % L3, '1980 shot slow', '2250 shot end']
        kept = []

        def last(log):
            if 'end.bmp' in log and not kept and os.path.exists(build.SETTINGS):
                with open(build.SETTINGS) as f:
                    kept.append(f.read())
            return bool(kept) or 'panic' in log
        log, files = build.play(50, last, pictures=True, settings='encounters=high\nfastwalk=1\n', saves=copy('clicks'), script='1 fast\n' + '\n'.join(orders) + '\n')
        self.assertNotIn('panic', log)
        self.assertEqual(CHANGE.findall(log), [('encounters', 'None'), ('encounters', 'High'), ('fastwalk', 'Off')])
        self.assertIn('encounters=High', kept[0])
        self.assertIn('fastwalk=0', kept[0])
        from bmp import Picture
        seen = {n: blue(Picture(p)) for n, p in files.items()}
        print(seen)
        for name in ('none', 'high', 'slow'):
            self.assertGreater(seen[name], seen['before'] + 200, name)
        self.assertLess(abs(seen['gone'] - seen['before']), 60)

    def test_in_a_town(self):
        # It takes effect at once: as many steps as with the option off.
        steps = []
        for before in ([], ['1690 pad %s 6' % L3]):
            log, _ = play(QUICKLOAD + before + ['1720 note', '1720 pad %s 100' % DOWN, '1810 note', '1820 shot walked'], 'walked', 'fastwalk=1\n', copy('clicks', TOWN))
            self.assertNotIn('panic', log)
            steps.append(int(re.findall(r'note: steps (\d+)', log)[-1]))
        self.assertGreater(steps[0], steps[1] * 1.4)

    def test_not_in_the_menu(self):
        log, _ = play(LOAD + ['1700 pad %s 6' % X, '1800 pad %s 6' % R3, '1830 pad %s 6' % L3, '1900 pad %s 6' % B, '2000 shot end'], 'end', '', copy('clicks'))
        self.assertEqual(CHANGE.findall(log), [])

    def test_not_in_a_battle(self):
        walk = ['%d pad %s 45' % (t, (LEFT, RIGHT)[i % 2]) for i, t in enumerate(range(1710, 2450, 50))]
        log, _ = play(LOAD + walk + ['2470 note', '2600 pad %s 6' % R3, '2630 pad %s 6' % L3, '2700 shot end'], 'end', 'encounters=high\n', copy('clicks'))
        self.assertNotIn('note: steps 0 battles 0', log.split('note:')[1])
        self.assertEqual(CHANGE.findall(log), [])


if __name__ == '__main__':
    unittest.main()
