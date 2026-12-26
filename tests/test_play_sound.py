"""The game's music and effects, recorded in Cemu before their volume, so in silence: run tools/build.py first."""
import os
import re
import sys
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path[:0] = [os.path.join(ROOT, 'tools'), os.path.join(ROOT, 'tests')]
import build

LINE = re.compile(r'sound ([\d.]+) ms a block, at worst ([\d.]+), blocks (\d+), voices (\d+), late (\d+), astray (\d+)')


def play(script, seconds=45, done=lambda log: True):
    log = build.play(seconds, lambda log: 'recorded' in log and done(log) or 'panic' in log, script=script)
    return log, build.recording() if os.path.exists(build.RECORDING) else ((), ())


def loudness(samples, size=320):
    """The mean size of each 10 ms."""
    return [sum(map(abs, samples[i:i + size])) / size for i in range(0, len(samples) - size + 1, size)]


TITLE = '1 fast\n'


class PlaySoundTest(unittest.TestCase):
    def assertClean(self, log):
        self.assertNotIn('panic', log)
        lines = LINE.findall(log)
        self.assertTrue(lines, log)
        self.assertEqual({(late, astray) for *_, late, astray in lines}, {('0', '0')}, lines)
        return lines

    def test_music_at_the_title(self):
        log, (left, right) = play(TITLE + '800 record 10\n')
        self.assertClean(log)
        self.assertEqual(len(left), 320000)
        self.assertGreater(sum(l > 100 for l in loudness(left)), 700)
        self.assertNotEqual(left, right)
        self.assertLess(max(map(abs, left + right)), 32767)

    def assertWhole(self, sound):
        """Music without a hole, a click or a piece heard twice. The loudest step of the title's is 5400."""
        for side in sound:
            self.assertGreater(min(loudness(side, 1600)), 100)
            self.assertLess(max(abs(b - a) for a, b in zip(side, side[1:])), 6500)
        left, blocks = sound[0], set()
        for i in range(0, len(left), 96):
            self.assertNotIn(left[i:i + 96], blocks)
            blocks.add(left[i:i + 96])

    def test_cursor(self):
        # At the usual speed: the title's music twice, the second time with its menu opened 130 frames in. What differs is its sound.
        sounds = []
        for press in ('', '560 press 100 6\n'):
            log, (left, _) = play('430 record 4\n' + press)
            self.assertClean(log)
            start = next(i for i, v in enumerate(left) if v)
            sounds.append((start, left[start:]))
        (_, plain), (start, moved) = sounds
        apart = loudness([b - a for a, b in zip(plain, moved)])
        first = next(i for i, l in enumerate(apart) if l > 50)
        self.assertLess(max(apart[:first]), 5)
        self.assertAlmostEqual(start / 32000 + first / 100, 130 / 60, delta=0.15)

    def test_long_load(self):
        log, sound = play(TITLE + '1500 record 6\n1560 busy 3000\n')
        self.assertClean(log)
        self.assertWhole(sound)

    def test_away(self):
        log, sound = play(TITLE + '1500 record 5\n1560 home 3000\n')
        self.assertClean(log)
        self.assertIn('home: the sound rests', log)
        self.assertIn('home: the game goes on', log)
        during = LINE.search(log, log.index('home: the game goes on'))  # The count that has the time away in it.
        self.assertLess(int(during[3]), 100)  # 3 s would be 1000.
        self.assertWhole(sound)

    def test_closed_while_playing(self):
        for how in ('1500 home 500 close\n', '1500 quit\n'):
            log = build.play(30, lambda log: 'log closed' in log, script=TITLE + how)
            self.assertIn('log closed', log)
            self.assertNotIn('did not stop', log)
            self.assertNotIn('panic', log)


if __name__ == '__main__':
    unittest.main()
