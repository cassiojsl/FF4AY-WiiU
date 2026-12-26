"""The buttons chosen by the player. Run tools/build.py first. Opens Cemu."""
import os
import sys
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path[:0] = [os.path.join(ROOT, 'tools'), os.path.join(ROOT, 'tests')]
import build
from bmp import Picture
from test_options import WHITE, alike, is_open

A, B, X, UP, DOWN = '8000', '4000', '2000', '200', '100'
# From the title to the page: Options, Controls, and its first line, what A does.
TO_THE_PAGE = [(800, A), (880, UP), (905, UP), (935, A), (960, DOWN), (985, DOWN), (1010, A)]


def play(pressed, shots, settings=''):
    script = [(f, 'pad %s 6' % b) for f, b in TO_THE_PAGE + pressed] + [(f, 'shot ' + n) for n, f in shots.items()]
    log, files = build.play(40, lambda log: log.count('.bmp') == len(shots) or 'panic' in log, pictures=True, settings=settings,
                            script='1 fast\n' + ''.join('%d %s\n' % s for s in sorted(script)))
    return log, {name: Picture(path) for name, path in files.items()}


class ButtonsTest(unittest.TestCase):
    def test_which_does_what(self):
        path = build.build_test('buttons_test', ['tests/buttons_test.c', 'src/log.c', 'src/mods/buttons.c', 'src/mods/choices.c'])
        log = build.play(30, lambda log: 'buttons: ok' in log or 'buttons: failed' in log, path)
        self.assertIn('buttons: ok', log)

    def test_chosen_in_the_page(self):
        # What A does goes to X. In the page A and B stay as they are; outside, X is what opens the menu again, and A does what X did.
        log, pictures = play([(1040, A), (1080, X), (1120, B), (1160, B), (1200, A), (1260, X)], {'waits': 1060, 'chosen': 1110, 'closed': 1195, 'a': 1250, 'x': 1310})
        self.assertNotIn('panic', log)
        self.assertIn('button_a: X\n', log)
        self.assertIn('button_x: A\n', log)
        self.assertNotEqual(pictures['waits'].data, pictures['chosen'].data)
        self.assertEqual([is_open(pictures[n]) for n in ('waits', 'chosen', 'closed', 'a', 'x')], [True, True, False, False, True])
        with open(build.SETTINGS_LEFT) as f:
            self.assertIn('\nbutton_a=X\n', f.read())

    def test_nothing_pressed(self):
        log, pictures = play([(1040, A), (1360, DOWN), (1400, B)], {'end': 1440})  # It waits 300 frames.
        self.assertNotRegex(log, 'button_[a-z]+: ')
        self.assertTrue(is_open(pictures['end']))

    def test_the_button_that_opens_the_page_stays_held(self):
        SHOTS = (1030, 1037, 1044, 1051, 1059, 1180)
        # B does what A did, and is held for long as it opens the page: which stays, and hears what A is to be.
        script = ''.join('%d pad %s 6\n' % (f, {A: B}.get(b, b)) for f, b in TO_THE_PAGE[:-1]) + '1010 pad %s 61\n1100 pad %s 6\n1140 pad %s 6\n' % (B, A, X)
        script = '\n'.join(sorted((script + ''.join('%d shot s%d\n' % (f, f) for f in SHOTS)).splitlines(), key=lambda line: int(line.split()[0]))) + '\n'
        log, files = build.play(40, lambda log: log.count('.bmp') == len(SHOTS) or 'panic' in log, pictures=True, settings='button_a=B\nbutton_b=A\n', script='1 fast\n' + script)
        self.assertIn('button_a: X\n', log)
        during = [Picture(files['s%d' % f]) for f in SHOTS]
        self.assertTrue(is_open(during[-1]))
        for one in during[:-1]:
            self.assertGreater(alike(one, during[0]), 0.995)

    def test_reset(self):
        log, _ = play([(1040, UP), (1070, UP), (1100, A)], {'end': 1130}, 'button_zl=ZR\nbutton_zr=ZL\n')
        self.assertIn('button_zl: ZL\n', log)
        self.assertIn('button_zr: ZR\n', log)


if __name__ == '__main__':
    unittest.main()
