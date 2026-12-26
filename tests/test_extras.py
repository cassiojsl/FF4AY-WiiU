"""The bestiary, the list of Bands and the music player, in Cemu: run tools/build.py first."""
import os
import re
import shutil
import sys
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path[:0] = [os.path.join(ROOT, 'tools'), os.path.join(ROOT, 'tests')]
import build
from bmp import Picture
from test_auto import AutoTest
from test_mods_play import copy
from test_play_sound import LINE, loudness

UP, DOWN, RIGHT, OK, BACK = '2', '1', '4', '100', '200'
EXTRAS = [(1000, UP), (1016, UP), (1032, UP), (1048, UP), (1070, OK)]  # In Options, which is opened before: Done, Adjust Screen, Language, Extras.
BEATEN = re.compile(r'bestiary: (\w+) (\d+) (\d+)\n')


def folder(name, **files):
    saves = os.path.join(build.CEMU, 'saves-' + name)
    shutil.rmtree(saves, ignore_errors=True)
    os.makedirs(saves)
    for file, text in files.items():
        with open(os.path.join(saves, file + '.txt'), 'w') as f:
            f.write(text)
    return saves


def read(saves, name):
    with open(os.path.join(saves, name)) as f:
        return f.read()


def lines(saves, name):
    return [line for line in read(saves, name).splitlines() if not line.startswith('#')]


class ExtrasTest(unittest.TestCase):
    def pages(self, moves, shots, saves, more='', settings=''):
        from test_options import keys
        orders = keys(*(EXTRAS + moves)) + ''.join('%d shot s%d\n' % (s, s) for s in shots) + more
        log, files = build.play(45, lambda log: log.count('.bmp') == len(shots) or 'panic' in log, pictures=True, settings=settings, saves=saves,
                                script='1 fast\n' + ''.join(sorted(orders.splitlines(True), key=lambda line: int(line.split()[0]))))
        self.assertNotIn('panic', log)
        self.assertNotIn('no picture', log)
        return log, [Picture(files['s%d' % s]) for s in shots]

    def test_beaten_ones_are_written(self):
        AutoTest.setUpClass()
        saves = copy('beaten')
        with open(os.path.join(saves, 'bestiary.txt'), 'w') as f:
            f.write('kain 5 7\nthis is no enemy\nkain 99999 1\n')
        with open(os.path.join(saves, 'bestiary.txt')) as f:
            before = f.read()
        from test_auto import MINUS, WALK
        from test_mods_play import play
        from test_play_save import LOAD
        walk = ['%d pad %s 45' % (1710 + 50 * i, b) for i, b in enumerate(WALK)]
        a = ['%d pad 8000 4' % t for t in range(3700, 5200, 50)]
        log, _ = play(LOAD + walk + ['2350 pad %s 6' % MINUS] + a + ['5300 shot end'], 'end', 'encounters=high\n', saves)
        self.assertNotIn('panic', log)
        beaten = BEATEN.findall(log)
        self.assertGreater(len(beaten), 0)
        last = {(tale, enemy): times for tale, enemy, times in beaten}
        self.assertEqual(sorted(lines(saves, 'bestiary.txt')), sorted(['kain 5 7'] + ['%s %s %s' % (*who, times) for who, times in last.items()]))
        self.assertEqual(read(saves, 'bestiary.txt.bad'), before)  # What was not understood is not lost.

    def test_learned_bands_are_written(self):
        from test_dlc import begin
        from test_mods_play import play
        from test_play_save import A
        saves = folder('porom')
        orders, start = begin('porom')
        orders += ['%d pad %s 6' % (f, A) for f in range(start + 400, 3600, 50)]
        log, _ = play(orders + ['3700 shot end'], 'end', '', saves)
        self.assertNotIn('panic', log)
        self.assertEqual(re.findall('bands: (.*)', log), ['20 is known'])
        (line,) = lines(saves, 'bands.txt')
        self.assertRegex(line, r'^20 [A-Z][A-Za-z ]+$')

    def test_only_the_beaten_are_shown(self):
        # Ceodore's: the first two rows are known, the third is not. A opens the first, right goes to the next, B goes back to its row.
        saves = folder('shown', bestiary='ceodore 0 3\nceodore 3 1\n')
        _, (names, first, second, back, unknown) = self.pages(
            [(1090, OK), (1120, OK), (1150, OK), (1180, RIGHT), (1210, BACK), (1240, DOWN), (1260, OK)], [1140, 1170, 1200, 1230, 1290], saves)
        art = (850, 70, 1010, 260)
        self.assertGreater(first.differs(second, art), 500)  # Another picture,
        self.assertGreater(names.differs(first, art), 500)
        self.assertGreater(names.differs(back, (250, 120, 320, 220)), 100)  # and the hand on the second row.
        self.assertLess(back.differs(unknown, (320, 110, 1040, 560)), 100)  # An unknown one does not open.
        self.assertFalse(os.path.exists(os.path.join(saves, 'bestiary.txt.bad')))

    def test_only_learned_bands_are_shown(self):
        saves = folder('learned', bands='0 Holy Blade\n')
        _, (names, first, back, unknown) = self.pages([(1090, DOWN), (1110, OK), (1140, OK), (1170, BACK), (1200, DOWN), (1220, OK)], [1130, 1160, 1190, 1250], saves)
        self.assertGreater(names.differs(first, (500, 150, 780, 230)), 500)  # Who takes part.
        self.assertLess(names.differs(back, (250, 100, 1040, 650)), 100)
        self.assertLess(back.differs(unknown, (320, 110, 1040, 560)), 100)

    def test_the_row_of_a_band_in_each_language(self):
        # Three facts, each a name in yellow and a value in white, none over another nor over the frame.
        for language in ('Portuguese', 'Spanish'):
            saves = folder('row', bands='1 Vibra Edge\n')
            _, (page,) = self.pages([(1090, DOWN), (1110, OK), (1140, DOWN), (1170, OK)], [1210], saves, settings='pixelfont=1\nlanguage=%s\n' % language)
            colors, last = [], 0
            for x in range(250, 1030):
                column = [page.at(x, y) for y in range(130, 165)]
                now = 'white' if any(min(c) > 235 for c in column) else 'yellow' if any(min(c[:2]) > 235 and c[2] < 160 for c in column) else ''
                if now and (not colors or colors[-1] != now):
                    self.assertGreater(x - last, 8, (language, x))  # Room between the two.
                    colors.append(now)
                last = x if now else last
            self.assertEqual(colors, ['yellow', 'white'] * 3, language)
            self.assertLess(last, 1015, language)

    def test_in_four_by_three(self):
        # The window is as large, and in the middle: all is where it was, but for a dot.
        shown = []
        for wide in (1, 0):
            saves = folder('narrow', bestiary='ceodore 0 3\n')
            _, (one,) = self.pages([(1090, OK), (1120, OK), (1150, OK)], [1180], saves, settings='widescreen=%d\n' % wide)
            shown.append(sum(g > r + 40 and g > b + 40 for r, g, b in (one.at(x, y) for y in range(70, 260) for x in range(850, 1010))))
        self.assertGreater(min(shown), 500)  # Its green cap and clothes.
        self.assertLess(abs(shown[0] - shown[1]), 100)

    def test_music(self):
        # At the usual speed. The title's, another, none, another and, once out of the list, the title's again.
        from test_options import keys
        moves = [(1090, UP), (1110, UP), (1130, OK), (1300, OK), (1600, OK), (1900, DOWN), (1920, OK), (2200, BACK)]
        orders = keys(*(EXTRAS + moves)) + '1180 record 20\n'
        log, (left, _) = build.play(75, script=''.join(sorted(orders.splitlines(True), key=lambda line: int(line.split()[0]))),
                                    done=lambda log: 'panic' in log or 'recorded' in log), build.recording()
        self.assertEqual(re.findall('music: (.*)', log), ['0', '-1', '1', '5 again'])
        second = [max(loudness(left[i:i + 32000])) for i in range(0, len(left) - 32000, 32000)]
        self.assertGreater(min(second[4:7]), 100)
        self.assertLess(min(second[8:12]), 5)
        self.assertGreater(max(second[14:17]), 100)
        self.assertGreater(max(second[17:]), 100)
        self.assertEqual({(late, astray) for *_, late, astray in LINE.findall(log)}, {('0', '0')})


if __name__ == '__main__':
    unittest.main()
