"""The menu from the game's own Settings, in a story, played in Cemu: run tools/build.py first."""
import os
import shutil
import sys
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path[:0] = [os.path.join(ROOT, 'tools'), os.path.join(ROOT, 'tests')]
import build
from bmp import Picture
from test_options import BLACK, alike
from walk import TO_THE_MAP, walk

OK, BACK, UP, DOWN, RIGHT, LEFT = '8000', '4000', '200', '100', '400', '800'  # Of the GamePad.
TO_THE_SCREEN = [(700, OK), (900, OK), (1100, OK), (1300, OK), (1710, '2000'), (1850, UP), (1880, UP), (1910, UP), (1940, OK)]
FIRST = 2050
STORY = os.path.join(build.CEMU, 'saves-story')


def play(name, before, pressed, shots):
    """Presses are 30 frames apart, from FIRST on. The story is the one saved at the start of the first tale."""
    saves = os.path.join(build.CEMU, 'saves-' + name)
    shutil.rmtree(saves, ignore_errors=True)
    shutil.copytree(STORY, saves)
    order = TO_THE_SCREEN + [(FIRST + 30 * i, p) for i, p in enumerate(pressed) if p]
    log, files = build.play(45, lambda log: log.count('.bmp') == len(shots) or 'panic' in log, pictures=True, settings=before, saves=saves,
                            script='1 fast\n' + ''.join('%d pad %s 6\n' % o for o in order) + ''.join('%d shot %s\n' % s for s in shots))
    return log, {k: Picture(path) for k, path in files.items()}


def at(presses):
    return FIRST + 30 * presses - 5  # Just before the next.


def make_story():
    if not os.path.exists(STORY):  # Kept for the next time: it takes a minute.
        script, last = walk(TO_THE_MAP + '!MuA.A..!')
        build.play(90, lambda log: last + '.bmp' in log or 'panic' in log, pictures=True, script=script, saves=STORY)


class SettingsScreenTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        make_story()

    def changed_as_started(self, before, after, line):
        """Changed on that line of the page Picture, it, Settings and the map are what they are when the game starts with that."""
        moves = [DOWN] * 5 + [OK, OK] + [DOWN] * line
        log, changed = play('a', before, moves + [RIGHT] + [BACK] * 4, [(at(len(moves)), 'before'), (at(len(moves) + 1), 'screen'), (at(len(moves) + 3), 'settings'), (2800, 'map')])
        self.assertNotIn('panic', log)
        self.assertNotIn('gx:', log)
        with open(build.SETTINGS_LEFT) as f:
            self.assertIn(after, f.read())
        log, started = play('b', after, moves + [None] + [BACK] * 4, [(at(len(moves) + 1), 'screen'), (at(len(moves) + 3), 'settings'), (2800, 'map')])
        for name in ('screen', 'settings'):
            self.assertGreater(alike(changed[name], started[name]), 0.995, name)
        self.assertLess(alike(changed['before'], started['screen']), alike(changed['screen'], started['screen']))
        self.assertGreater(alike(changed['map'], started['map']), 0.99)
        return changed

    def test_widescreen_off(self):
        changed = self.changed_as_started('widescreen=1\n', 'widescreen=0\n', 0)
        self.assertEqual(changed['map'].at(80, 360), BLACK)

    def test_widescreen_on(self):
        changed = self.changed_as_started('widescreen=0\n', 'widescreen=1\n', 0)
        self.assertNotEqual(changed['map'].at(80, 360), BLACK)

    def test_filter(self):
        self.changed_as_started('filter=Sharp\n', 'filter=Bilinear\n', 1)

    def test_font(self):
        self.changed_as_started('pixelfont=Smooth\n', 'pixelfont=Pixel\n', 3)

    def test_every_line_is_reached_both_ways(self):
        # Eight lines: all the way down is where it began, and so is all the way up. The hand is somewhere else on each.
        log, seen = play('a', None, [DOWN] * 8 + [UP] * 8, [(at(n), 'n%d' % n) for n in range(17)])
        self.assertNotIn('panic', log)
        hands = [bytes(b for y in range(120, 580, 2) for b in bytes(seen['n%d' % n].at(145, y))) for n in range(17)]
        self.assertEqual(len(set(hands[:8])), 8)
        self.assertEqual(hands[:9], hands[16:7:-1])
        self.assertEqual(hands[0], hands[8])

    def test_the_language_is_only_in_the_menu(self):
        # Where the game had it, left and right do nothing.
        log, seen = play('a', None, [DOWN] * 5 + [RIGHT, LEFT], [(at(5), 'there'), (at(6), 'right'), (at(7), 'left')])
        self.assertNotIn('panic', log)
        for name in ('right', 'left'):
            self.assertGreater(alike(seen[name], seen['there']), 0.9999)


if __name__ == '__main__':
    unittest.main()
