"""Saves, starts again and goes on, in Cemu: run tools/build.py first. Takes about two minutes, most of it the way to the map."""
import os
import shutil
import sys
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path[:0] = [os.path.join(ROOT, 'tools'), os.path.join(ROOT, 'tests')]
import build
from bmp import Picture
from test_play_sound import LINE
from walk import TO_THE_MAP, walk

SIZES = {'banner.bin': 0xBAA0, 'system.bin': 0x200, 'savesus.bin': 0x3C00, **{'save%d.bin' % i: 0x7000 for i in range(15)}}
A, B, UP, DOWN, X = '8000', '4000', '200', '100', '2000'  # The GamePad's.
LOAD = ['700 pad %s 6' % A, '900 pad %s 6' % A, '1100 pad %s 6' % A, '1300 pad %s 6' % A]


def play(script, last, saves, seconds=50):
    log, files = build.play(seconds, lambda log: last + '.bmp' in log or 'panic' in log, pictures=True, script=script, saves=saves)
    return log, {name: Picture(path) for name, path in files.items()}


def alike(one, other):
    """The share of a grid of pixels that is the same in both, but for the sea, which moves."""
    points = [(x, y) for x in range(40, 1240, 8) for y in range(40, 680, 8)]
    land = [p for p in points if one.at(*p)[2] <= max(one.at(*p)[:2])]
    return sum(max(abs(a - b) for a, b in zip(one.at(*p), other.at(*p))) < 24 for p in land) / len(land), len(land)


class PlaySaveTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.saves = os.path.join(build.CEMU, 'saves-play')
        shutil.rmtree(cls.saves, ignore_errors=True)
        script, last = walk(TO_THE_MAP + '!MuA.A..!')
        cls.first_log, pictures = play(script, last, cls.saves, 90)
        cls.on_the_map = pictures[sorted(pictures, key=lambda n: int(n[1:]))[0]] if len(pictures) == 2 else None

    def copy(self, name):
        path = os.path.join(build.CEMU, name)
        shutil.rmtree(path, ignore_errors=True)
        shutil.copytree(self.saves, path)
        return path

    def read(self, folder, name):
        with open(os.path.join(folder, name), 'rb') as f:
            return f.read()

    def test_sound_on_the_way(self):
        lines = LINE.findall(self.first_log)
        self.assertEqual({line[-2:] for line in lines}, {('0', '0')})
        self.assertGreater(max(int(line[3]) for line in lines), 10)

    def test_the_first_run_leaves_the_wiis_files(self):
        self.assertNotIn('panic', self.first_log)
        self.assertNotIn('Error!!', self.first_log)
        self.assertEqual({n: os.path.getsize(os.path.join(self.saves, n)) for n in os.listdir(self.saves) if n != 'tmp'}, SIZES)
        self.assertTrue(any(self.read(self.saves, 'save0.bin')))
        self.assertFalse(any(self.read(self.saves, 'save1.bin')) or any(self.read(self.saves, 'savesus.bin')))

    def test_goes_on_where_it_was(self):
        folder = self.copy('saves-again')
        log, pictures = play('1 fast\n' + '\n'.join(LOAD) + '\n1700 shot loaded\n', 'loaded', folder)
        self.assertNotIn('panic', log)
        share, points = alike(self.on_the_map, pictures['loaded'])
        self.assertGreater(points, 200)
        self.assertGreater(share, 0.95)
        self.assertEqual(self.read(folder, 'save0.bin'), self.read(self.saves, 'save0.bin'))

    def test_options_with_a_save(self):
        # The title has one more entry then, and starts on it. To Options, there to Adjust Screen, back, and out.
        folder = self.copy('saves-options')
        orders = ['700 pad %s 6' % A] + ['%d pad %s 6' % (f, UP) for f in (900, 930, 960)] + ['1000 shot title', '1010 pad %s 6' % A, '1060 pad %s 6' % UP]
        orders += ['1090 pad %s 6' % UP, '1120 pad %s 6' % A, '1330 shot adjust'] + ['%d pad %s 6' % (f, DOWN) for f in (1340, 1370, 1400)]
        log, pictures = play('1 fast\n' + '\n'.join(orders) + '\n1430 pad %s 6\n1680 shot page\n1690 pad %s 6\n1740 shot out\n' % (A, B), 'out', folder)
        self.assertNotIn('panic', log)
        self.assertEqual([log.count('options: ' + what) for what in ('open', 'closed')], [2, 2])
        # The title is white there, Adjust Screen black, the page neither.
        self.assertEqual([pictures[n].at(300, 660) == (255, 255, 255) for n in ('title', 'page', 'out')], [True, False, True])
        self.assertEqual(pictures['adjust'].at(4, 4), (0, 0, 0))

    def test_quicksave(self):
        folder = self.copy('saves-quick')
        orders = LOAD + ['1700 pad %s 6' % X, '1800 pad %s 6' % UP, '1850 pad %s 6' % UP, '1900 pad %s 6' % A, '2000 pad %s 6' % UP, '2050 pad %s 6' % A]
        log, _ = play('1 fast\n' + '\n'.join(orders) + '\n2200 shot quick\n', 'quick', folder)
        self.assertIn('save: savesus.bin written', log)
        self.assertTrue(any(self.read(folder, 'savesus.bin')))
        log, pictures = play('1 fast\n' + '\n'.join(LOAD[:2] + ['1100 pad %s 6' % UP, '1200 pad %s 6' % A]) + '\n1500 shot resumed\n', 'resumed', folder)
        self.assertGreater(alike(self.on_the_map, pictures['resumed'])[0], 0.95)

    def test_save_cut_short(self):
        folder = self.copy('saves-short')
        short = self.read(folder, 'save0.bin')[:0x100]
        with open(os.path.join(folder, 'save0.bin'), 'wb') as f:
            f.write(short)
        log, _ = play('1 fast\n700 pad %s 6\n1000 shot title\n' % A, 'title', folder)
        self.assertNotIn('panic', log)
        self.assertEqual(self.read(folder, 'save0.bin.bad'), short)

    def test_full_card(self):
        folder = self.copy('saves-full')
        orders = LOAD + ['1600 full', '1700 pad %s 6' % X, '1800 pad %s 6' % UP, '1900 pad %s 6' % A, '2050 pad %s 6' % A, '2150 pad %s 6' % UP, '2200 pad %s 6' % A]
        log, _ = play('1 fast\n' + '\n'.join(orders) + '\n2500 shot full\n', 'full', folder)
        self.assertNotIn('panic', log)
        self.assertIn('could not write', log)
        self.assertNotIn('the game asks for', log)  # It goes on: there may be hours to lose.
        self.assertEqual(self.read(folder, 'save0.bin'), self.read(self.saves, 'save0.bin'))

    def test_nowhere_to_save(self):
        wall = os.path.join(build.BUILD, 'saves-wall')
        with open(wall, 'w') as f:
            f.write('x')
        log, files = build.play(40, lambda log: 'log closed' in log or 'panic' in log, pictures=True, saves=wall,
                                script='1 fast\n600 shot told\n700 pad %s 6\n' % A)
        self.assertNotIn('panic', log)
        self.assertGreater(len(Picture(files['told']).colors()), 16)  # Not a black screen.
        self.assertIn('the game asks for', log)
        self.assertIn('log closed', log)


if __name__ == '__main__':
    unittest.main()
