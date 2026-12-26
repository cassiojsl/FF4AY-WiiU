"""The HOME button, as far as Cemu can tell: it has no HOME menu, so a script says when the system takes the screens."""
import os
import sys
import time
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path[:0] = [os.path.join(ROOT, 'tools'), os.path.join(ROOT, 'tests')]
import build
from bmp import Picture
from walk import OPENING


class HomeTest(unittest.TestCase):
    def test_away_and_back(self):
        log, files = build.play(40, lambda log: 'after.bmp' in log or 'panic' in log, pictures=True, script='300 shot before\n301 home 2000\n420 shot after\n')
        self.assertNotIn('panic', log)
        lines = [l for l in log.splitlines() if l.startswith('home: ')]
        self.assertEqual(lines, ['home: asked for', 'home: the sound rests', 'home: the picture is kept', 'home: the game waits',
                                 'home: back', 'home: the picture is back', 'home: the game goes on', 'home: a frame was drawn'], log)
        # Nothing of the game between the two, not even a frame.
        between = log[log.index('the game waits'):log.index('the game goes on')]
        self.assertNotIn('frame', between)
        self.assertGreater(len(Picture(files['after']).colors()), 16)

    def test_the_log_of_the_run_before_is_kept(self):
        # Who sees the game stop opens it again, and what tells why would be gone.
        for last in ('how it stopped\n', 'and then again\n'):
            log = build.play(30, lambda log: 'enter g_main' in log, last=last)
            self.assertNotIn(last, log)
            with open(build.LAST_LOG) as f:
                self.assertEqual(f.read(), last)

    def test_a_scene_begun_after_it(self):
        # The menu takes the fast memory and gives it back as if nobody had any: what scenes are drawn into must not come to lie over the picture.
        script = '\n'.join(sorted(['1 fast', '420 home 500', *OPENING[:12], '3800 shot sea'], key=lambda line: int(line.split()[0]))) + '\n'
        log, files = build.play(50, lambda log: 'sea.bmp' in log or 'panic' in log, pictures=True, script=script)
        self.assertIn('sea', files, log)
        self.assertIn('the menu took', log)
        self.assertNotIn('panic', log)
        self.assertNotIn('no fast memory', log)
        sea = Picture(files['sea'])
        blue = [sea.at(x, y) for x in range(100, 500, 40) for y in range(260, 340, 20)]
        self.assertTrue(all(b > 150 and b > r for r, g, b in blue), blue)

    def test_busy_with_a_long_load(self):
        # The first time the screens come back while the game is still busy, the second it wants to draw before they do.
        script = '1 fast\n300 home 500\n300 busy 12000\n420 home 5000\n420 busy 12000\n600 shot after\n'
        log, files = build.play(60, lambda log: 'after.bmp' in log or 'panic' in log, pictures=True, script=script)
        self.assertNotIn('panic', log)
        steps = ('asked for', 'the picture is kept', 'back', 'the picture is back', 'a frame was drawn')
        lines = [l for l in log.splitlines() if l.startswith('home: ') and l[6:] not in steps]
        self.assertEqual(lines, ['home: the sound rests', 'home: the game is busy', 'home: the game goes on', 'home: the game wants to draw', 'home: the screens are given back',
                                 'home: the sound rests', 'home: the game is busy', 'home: the game wants to draw', 'home: the screens are given back',
                                 'home: the game goes on'], log)
        self.assertIn('late 0, astray 0', log[log.rindex('late '):])
        self.assertGreater(len(Picture(files['after']).colors()), 16)

    def test_closed_from_the_menu(self):
        closed = []

        def done(log):
            if 'log closed' in log and not closed:
                closed.append(time.time())
            return bool(closed) and time.time() > closed[0] + 1

        log = build.play(40, done, script='300 home 1000 close\n')
        self.assertIn('home: the game waits', log)
        self.assertNotIn('goes on', log)
        self.assertNotIn('did not stop', log)
        self.assertIn('log closed', log)


if __name__ == '__main__':
    unittest.main()
