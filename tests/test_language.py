"""The game in Portuguese and Spanish: run tools/build.py first. Opens Cemu."""
import os
import sys
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path[:0] = [os.path.join(ROOT, 'tools'), os.path.join(ROOT, 'tests')]
import build
from bmp import Picture
from test_options import OK, UP as KEY_UP, keys
from test_play_save import A


class FileTest(unittest.TestCase):
    def test_a_file(self):
        path = build.build_test('language_test', ['tests/language_test.c', 'src/log.c', 'src/mods/choices.c', 'src/mods/language.c'])
        log = build.play(30, lambda log: 'language: ok' in log or 'language: failed' in log or 'panic' in log, path)
        self.assertIn('language: ok', log)


class LanguageTest(unittest.TestCase):
    def play(self, orders, last, settings=''):
        log, files = build.play(60, lambda log: last + '.bmp' in log or 'panic' in log, pictures=True, settings=settings, script='1 fast\n' + '\n'.join(orders) + '\n')
        self.assertNotIn('panic', log)
        return log, {n: Picture(p) for n, p in files.items()}

    def test_chosen(self):
        """Options, Language, Portuguese: nothing is brought from anywhere."""
        pressed = [(1010 + 30 * i, b) for i, b in enumerate((KEY_UP, KEY_UP, KEY_UP, OK, KEY_UP, KEY_UP, OK))]
        log, _ = self.play(keys(*pressed).split('\n')[:-1] + ['1300 shot out'], 'out')
        self.assertIn('language: Portuguese', log)

    def test_portuguese(self):
        orders = ['700 pad %s 6' % A, '900 shot title', '910 pad %s 6' % A, '1100 pad %s 6' % A, '1500 shot tale'] + ['%d pad %s 6' % (t, A) for t in range(1600, 5000, 50)]
        orders += ['%d shot s%d' % (t, t) for t in range(2025, 5000, 300)] + ['5001 shot end']
        orders.sort(key=lambda o: int(o.split()[0]))
        log, _ = self.play(orders, 'end', 'language=Portuguese\n')
        self.assertIn('language: fld/message.dat: ', log)
        self.assertIn('language: progmes.dat: ', log)
        self.assertNotIn('left as it was', log)
        self.assertNotIn('could not be read', log)

    def test_japanese(self):
        orders = ['900 shot title', '910 pad %s 6' % A, '1100 pad %s 6' % A, '1500 shot tale'] + ['%d pad %s 6' % (t, A) for t in range(1600, 4000, 50)]
        orders += ['%d shot s%d' % (t, t) for t in range(2025, 4000, 300)] + ['4001 shot end']
        orders.sort(key=lambda o: int(o.split()[0]))
        log, pictures = self.play(['700 pad %s 6' % A] + orders, 'end', 'language=Japanese\n')
        dark = sum(max(pictures['title'].at(x, y)) < 60 for x in range(350, 910, 2) for y in range(120, 156, 2))
        self.assertGreater(dark, 200)  # The name of the game in Japanese letters, over the other.
        self.assertIn('language: progmes.dat: 1 texts changed', log)

    def test_french_is_the_games_own(self):
        log, _ = self.play(['700 pad %s 6' % A, '900 shot title'], 'title', 'language=French\n')
        self.assertIn('language: progmes.dat: 1 texts changed', log)

    def test_spanish(self):
        log, _ = self.play(['700 pad %s 6' % A, '900 shot title'], 'title', 'language=Spanish\n')
        self.assertIn('language: progmes.dat: ', log)


if __name__ == '__main__':
    unittest.main()
