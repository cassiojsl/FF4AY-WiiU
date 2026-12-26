"""Plays the game in Cemu with each kind of controller: run tools/build.py first."""
import os
import sys
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, 'tools'))
import build
from bmp import Picture

A, B, DOWN, HOME = '8000', '4000', '100', '2'  # The GamePad's.
TO_A_SCENE = (800, 950, *range(1102, 3700, 330))


def play(orders, last, **options):
    script = '1 fast\n' + '\n'.join(orders) + '\n'
    log, files = build.play(60, lambda log: last in log or 'panic' in log, pictures=True, script=script, **options)
    return log, {name: Picture(path) for name, path in files.items()}


def controllers(log):
    return [l.split('controller 1: ')[1] for l in log.splitlines() if 'controller 1: ' in l]


class PlayControlsTest(unittest.TestCase):
    def test_gamepad_from_the_title_to_a_scene(self):
        # Through the title, and on to the introduction.
        orders = ['400 pad %s 6' % A]
        log, pictures = play(orders + ['%d pad %s 6' % (f, A) for f in TO_A_SCENE] + ['3900 shot pad'], 'pad.bmp')
        self.assertNotIn('panic', log)
        self.assertEqual(controllers(log), ['classic'])
        self.assertGreater(len(pictures['pad'].colors()), 64)

    def test_another_controller_takes_over(self):
        # The Wii Remote goes away holding a button, and the GamePad goes on from there.
        orders = ['400 press 100 6', '440 press 1 400', '460 gone', '500 pad %s 6' % B, '560 pad %s 6' % A]
        orders += ['%d pad %s 6' % (f + 60, A) for f in TO_A_SCENE]
        log, pictures = play(orders + ['4000 shot taken'], 'taken.bmp')
        self.assertNotIn('panic', log)
        self.assertEqual(controllers(log), ['remote', 'none', 'classic'])

    def test_last_one_pressed_commands(self):
        log, _ = play(['300 press 1 6', '400 pad %s 6' % DOWN, '500 press 1 6', '600 shot end'], 'end.bmp')
        self.assertEqual(controllers(log), ['remote', 'classic', 'remote'])

    def test_home_is_not_the_games(self):
        log, _ = play(['300 press 8000 6', '400 pad %s 6' % HOME, '500 press 8000 6', '600 shot end'], 'end.bmp')
        self.assertNotIn('panic', log)
        self.assertNotIn('PRESS HOME', log)


if __name__ == '__main__':
    unittest.main()
