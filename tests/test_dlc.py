"""The tales of the DLC, in Cemu: run tools/build.py first. Each is started from Select Story and played through its first scenes."""
import os
import shutil
import sys
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path[:0] = [os.path.join(ROOT, 'tools'), os.path.join(ROOT, 'tests')]
import build
from bmp import Picture
from extract import GAME, own_wads, sort_wads
from test_play_save import alike

A, B, UP, DOWN, X = '8000', '4000', '200', '100', '2000'  # The GamePad's.
TALES = 'rydia', 'yang', 'palom', 'edge', 'porom', 'edward', 'lunarians', 'crystals'
WITHOUT = 'ff4tay-without-dlc'
QUICKLOAD = ['700 pad %s 6' % A, '900 pad %s 6' % A, '1100 pad %s 6' % UP, '1200 pad %s 6' % A]


def begin(tale):
    """(orders, the frame at which it starts)"""
    at = TALES.index(tale)
    orders = ['700 pad %s 6' % A, '900 pad %s 6' % DOWN, '1000 pad %s 6' % A] + ['%d pad %s 6' % (1200 + i * 40, DOWN) for i in range(at)]
    frame = 1250 + at * 40
    return orders + ['%d pad %s 6' % (frame, A), '%d pad %s 6' % (frame + 60, UP), '%d pad %s 6' % (frame + 100, A)], frame + 200


def press(first, *buttons, every=60):
    return ['%d pad %s 6' % (first + i * every, b) for i, b in enumerate(buttons) if b]


def play(orders, shots, saves=None, without=False, seconds=40):
    script = '1 fast\n' + ('0 folder %s\n' % WITHOUT if without else '') + '\n'.join(orders + ['%d shot %s' % (f, n) for n, f in shots.items()]) + '\n'
    log, files = build.play(seconds, lambda log: log.count('.bmp') == len(shots) or 'panic' in log, pictures=True, script=script, saves=saves)
    return log, {n: Picture(p) for n, p in files.items()}


class TalesTest(unittest.TestCase):
    def tale(self, name):
        orders, start = begin(name)
        shots = {'t%d' % i: start + 700 + i * 300 for i in range(8)}
        log, pictures = play(orders + ['%d pad %s 6' % (f, A) for f in range(start + 400, start + 2900, 50)], shots)
        self.assertNotIn('panic', log)
        self.assertNotIn('not there', log)
        self.assertNotIn('could not be read', log)
        self.assertEqual(set(pictures), set(shots))
        rich = [p for p in pictures.values() if len(p.colors()) > 40]
        self.assertGreaterEqual(len(rich), 4, 'scenes, not black or a single window')
        points = [(x, y) for x in range(20, 1280, 40) for y in range(20, 720, 40)]
        self.assertGreaterEqual(len({tuple(p.at(*at) for at in points) for p in rich}), 3, 'they go on')


for _name in TALES:
    setattr(TalesTest, 'test_' + _name, lambda self, name=_name: self.tale(name))


class TaleSavesTest(unittest.TestCase):
    """Porom's: a quicksave in her town."""
    @classmethod
    def setUpClass(cls):
        cls.saves = os.path.join(build.CEMU, 'saves-dlc')
        shutil.rmtree(cls.saves, ignore_errors=True)
        orders, start = begin('porom')
        orders += ['%d pad %s 6' % (f, A) for f in range(start + 400, 5600, 50)] + press(5800, X, None, UP, UP, A, None, UP, A)
        cls.log, cls.pictures = play(orders, {'town': 5750, 'quick': 6500}, cls.saves)
        cls.folder = os.path.join(build.SD, WITHOUT)
        shutil.rmtree(cls.folder, ignore_errors=True)
        os.makedirs(cls.folder)
        shutil.copy(sort_wads(own_wads(ROOT))[GAME].path, os.path.join(cls.folder, 'game.wad'))
        shutil.copy(os.path.join(ROOT, 'keys', 'common-key.bin'), cls.folder)

    @classmethod
    def tearDownClass(cls):
        shutil.rmtree(cls.folder, ignore_errors=True)

    def copy(self):
        path = os.path.join(build.CEMU, 'saves-dlc-again')
        shutil.rmtree(path, ignore_errors=True)
        shutil.copytree(self.saves, path)
        return path

    def read(self, folder, name):
        with open(os.path.join(folder, name), 'rb') as f:
            return f.read()

    def test_saved(self):
        self.assertNotIn('panic', self.log)
        self.assertTrue(any(self.read(self.saves, 'savesus.bin')))

    def test_goes_on(self):
        log, pictures = play(QUICKLOAD, {'on': 1700}, self.copy())
        self.assertNotIn('panic', log)
        share, points = alike(self.pictures['town'], pictures['on'])
        self.assertGreater(points, 200)
        self.assertGreater(share, 0.95)

    def test_without_the_dlc(self):
        """Its save is there and its files are not: the game says so, goes back to its title, and the save is as it was."""
        folder = self.copy()
        log, pictures = play(QUICKLOAD + ['1500 pad %s 6' % A], {'title': 850, 'told': 1400, 'back': 1900}, folder, without=True)
        self.assertNotIn('panic', log)
        self.assertGreater(alike(pictures['title'], pictures['back'])[0], 0.98)
        self.assertLess(alike(pictures['title'], pictures['told'])[0], 0.95)
        self.assertEqual(self.read(folder, 'savesus.bin'), self.read(self.saves, 'savesus.bin'))


if __name__ == '__main__':
    unittest.main()
