"""The filters of the picture, on the map of the story's save: run tools/build.py first. Opens Cemu."""
import os
import sys
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path[:0] = [os.path.join(ROOT, 'tools'), os.path.join(ROOT, 'tests')]
from test_battle_windows import WALK
from test_mods_play import NOTE, copy, play
from test_play_save import LOAD, X
from test_settings_screen import make_story

DOT = 3
SPOTS = [(x, y) for x in range(400, 900, 6) for y in range(150, 570, 6)]


def see(settings):
    """The map and the game's menu, both still."""
    log, pictures = play(LOAD + ['1700 shot map', '1710 pad %s 6' % X, '1850 shot menu', '1860 shot end'], 'end', settings, copy('filter'))
    if 'panic' in log:
        raise AssertionError(log)
    return pictures


class FilterTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        make_story()
        cls.sharp = see('filter=Sharp\n')

    def middle(self, x, y, left=-8):
        """The middle of the dot that has this place."""
        return left + (x - left) // DOT * DOT + 1, y // DOT * DOT + 1

    def same_menu(self, pictures):
        for x, y in SPOTS[::7]:
            self.assertEqual(pictures['menu'].at(x, y), self.sharp['menu'].at(x, y))

    def test_gray(self):
        gray = see('saturation=0\n')
        self.assertTrue(all(max(c) - min(c) <= 1 for c in (gray['map'].at(*p) for p in SPOTS)))
        self.assertFalse(all(max(c) - min(c) <= 1 for c in (self.sharp['map'].at(*p) for p in SPOTS)))
        self.same_menu(gray)

    def test_lines(self):
        lines = see('filter=Scanlines\n')
        for x, y in SPOTS[::5]:
            x, y = self.middle(x, y)
            was = self.sharp['map'].at(x, y)
            for row, light in ((-1, 0.745), (0, 1.12), (1, 0.745)):
                for a, b in zip(was, lines['map'].at(x, y + row)):
                    self.assertAlmostEqual(b, min(255, a * light), delta=2.5)
        self.same_menu(lines)

    def test_soft_keeps_the_middles(self):
        pictures, same = see('filter=Soft\n'), 0
        for spot in SPOTS:
            at = self.middle(*spot)
            same += max(abs(a - b) for a, b in zip(self.sharp['map'].at(*at), pictures['map'].at(*at))) <= 2
        self.assertGreater(same / len(SPOTS), 0.97)
        edges = [(x + dx, y) for x, y in (self.middle(*s) for s in SPOTS) for dx in (-1, 1)]
        changed = sum(self.sharp['map'].at(*e) != pictures['map'].at(*e) for e in edges)
        self.assertGreater(changed, len(edges) / 20)
        self.same_menu(pictures)

    def test_soft_is_between(self):
        """At the side of a dot, 23% of the next one's color: Sharp has none, and Bilinear 33%."""
        soft, seen = see('filter=Soft\n'), 0
        for spot in SPOTS:
            x, y = self.middle(*spot)
            here, there = self.sharp['map'].at(x, y), self.sharp['map'].at(x + DOT, y)
            for a, b, now in zip(here, there, soft['map'].at(x + 1, y)):
                if abs(a - b) > 60:
                    self.assertAlmostEqual((now - a) / (b - a), 0.235, delta=0.03)
                    seen += 1
        self.assertGreater(seen, 100)

    def lines(self, picture):
        """How much lighter the first row of a dot is than the second, in the GamePad's picture of the scene's middle."""
        rows = [sum(picture.at(x, y + row)[1] for x in range(270, 600, 4) for y in range(100, 280, 2)) for row in range(2)]
        return rows[0] / rows[1]

    def test_the_gamepad(self):
        """It has 480 rows: two for each dot of a scene, a light one and a dark one. Where there is no scene, its picture is the TV's."""
        self.assertNotIn('map-gamepad', self.sharp)
        for name in 'Scanlines', 'CRT':
            seen = see('filter=%s\n' % name)
            self.assertGreater(self.lines(seen['map-gamepad']), 1.25, name)
            self.assertNotIn('menu-gamepad', seen)

    def test_windows_on_the_gamepad(self):
        """What is over a scene has no lines there either: it is the TV's, made smaller."""
        for wide in 1, 0:
            for _ in range(3):  # Whether enemies come is drawn by lot.
                log, pictures = play(LOAD + WALK + ['2590 note', '2600 shot battle', '2610 shot end'], 'end', 'encounters=high\nfilter=Scanlines\nwidescreen=%d\n' % wide,
                                     copy('filter'))
                self.assertNotIn('panic', log)
                if int(NOTE.findall(log)[-1][1]):
                    break
            else:
                self.fail('no battle in three walks')
            tv, pad = pictures['battle'], pictures['battle-gamepad']
            self.assertGreater(self.lines(pad), 1.15, wide)
            for x, y in [(x, y) for x in range(4, 850, 7) for y in range(330, 476, 5)]:
                left, top = int((x + 0.5) * 1280 / 854 - 0.5), int((y + 0.5) * 1.5 - 0.5)
                around = [tv.at(left + i, top + j) for i in range(2) for j in range(2)]
                for c, now in enumerate(pad.at(x, y)):
                    self.assertTrue(min(a[c] for a in around) - 3 <= now <= max(a[c] for a in around) + 3, (wide, x, y, now, around))

    def test_television(self):
        crt = see('filter=CRT\n')
        rows = [sum(crt['map'].at(x, y // DOT * DOT + r)[1] for x, y in SPOTS) for r in range(3)]  # Green: the blue of the sea is at its most already.
        self.assertGreater(rows[1], 1.2 * max(rows[0], rows[2]))
        self.same_menu(crt)


if __name__ == '__main__':
    unittest.main()
