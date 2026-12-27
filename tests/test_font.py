"""The pixel letters: in the form the game unpacks, and chosen in the game. Run tools/build.py first."""
import os
import struct
import sys
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path[:0] = [os.path.join(ROOT, 'tools'), os.path.join(ROOT, 'tests')]
import build
from bmp import Picture
from words import unpack
from make_font import pack
from test_options import keys

WHITE, BLACK = (255, 255, 255), (0, 0, 0)


def letters(name):
    with open(os.path.join(ROOT, 'src', 'os', 'font', name), 'rb') as f:
        packed = f.read()
    return packed, unpack(packed)


def gray(picture, x, y):
    return sum(picture.at(x, y)) // 3


class FontTest(unittest.TestCase):
    def test_sharp_ones_cover_the_others(self):
        small, large = letters('western.bin')[1], letters('sharp.bin')[1]
        self.assertEqual(len(large), 1024 * 1024 // 2)
        apart = inked = 0
        for code in range(33, 127):
            left, top = (code - 32) % 21 * 24, (code - 32) // 21 * 24
            for y in range(top, top + 24):
                for x in range(left, left + 24):
                    row = 272 + (y // 8 * 64 + x // 8) * 16 + y % 8 * 2
                    was = ((small[row] << 8 | small[row + 1]) >> 14 - 2 * (x % 8) & 3) * 5
                    now = sum((large[(y * 2 + dy) * 512 + x] >> 4) + (large[(y * 2 + dy) * 512 + x] & 15) for dy in (0, 1)) / 4
                    apart, inked = apart + abs(was - now), inked + was
        self.assertLess(apart / inked, 0.25)

    def test_sharp_in_the_game(self):
        # The same menu, with fewer dots between black and white than there were with the letters of the Wii's size.
        log, files = build.play(30, lambda log: 'page.bmp' in log or 'panic' in log, pictures=True, settings='pixelfont=0\n', script='1 fast\n' + keys() + '1000 shot page\n')
        self.assertNotIn('panic', log)
        page, middle, ink = Picture(files['page']), 0, 0
        for y in range(130, 560):
            for x in range(320, 640):
                red = page.at(x, y)[0]
                middle, ink = middle + (110 < red < 215), ink + (red >= 215)
        print(middle / ink)
        self.assertLess(middle / ink, 0.8)  # 0.6 on this page, and 0.99 with the letters of that size.

    def test_packs(self):
        for data in (b'', b'a', b'abc' * 7, bytes(5000), bytes(range(256)) * 20, b'x' * 0x111 + b'y' + b'x' * 0x112):
            self.assertEqual(unpack(pack(data)), data)

    def test_nothing_of_the_letter_below(self):
        for name in ('pixel.bin', 'classic.bin'):
            sheet = letters(name)[1]
            for top in range(0, 11 * 24, 24):
                for x in range(0, 512, 8):
                    at = 272 + (top // 8 * 64 + x // 8) * 16 + top % 8 * 2
                    self.assertEqual(sheet[at:at + 2], bytes(2), name)

    def test_same_form_as_the_other(self):
        (packed, pixel), (_, western) = letters('pixel.bin'), letters('western.bin')
        self.assertLess(len(packed), 0x3000)  # The Wii's room for them, which is what the game reads.
        self.assertEqual(len(pixel), len(western))
        self.assertEqual(pixel[:10] + pixel[14:48], western[:10] + western[14:48])
        for code in range(33, 127):
            self.assertIn(pixel[48 + code - 32], range(1, 25), chr(code))

    def test_the_classic_ones(self):
        (packed, classic), (_, western) = letters('classic.bin'), letters('western.bin')
        self.assertLess(len(packed), 0x3000)
        self.assertEqual(len(classic), len(western))
        self.assertEqual(classic[:10] + classic[14:48], western[:10] + western[14:48])

        def dots(letter):
            code = letter.encode('cp1252')[0] - 32
            left, top = code % 21 * 24, code // 21 * 24
            at = lambda x, y: 272 + (y // 8 * 64 + x // 8) * 16 + y % 8 * 2
            return {(x, y) for y in range(24) for x in range(24)
                    if (classic[at(left + x, top + y)] << 8 | classic[at(left + x, top + y) + 1]) >> 14 - 2 * ((left + x) % 8) & 3}
        for code in range(33, 127):
            self.assertIn(classic[48 + code - 32], range(1, 25), chr(code))
            self.assertTrue(dots(chr(code)), chr(code))
        # What the font lacks: a letter with its accent is that letter and something over or under it.
        for word in ('aáàâãä', 'eéèêë', 'oóôõ', 'uúùûü', 'cç', 'nñ', 'AÁÀÂÃ', 'EÉÊ', 'OÓÔÕ', 'CÇ', 'NÑ'):
            for accented in word[1:]:
                self.assertLess(dots(word[0]), dots(accented), accented)
        self.assertEqual(max(y for _, y in dots('A')), max(y for _, y in dots('a')))
        # The font's own g is easily read as an 8. This one is as high as an o, and has a tail.
        rows = {letter: [y for _, y in dots(letter)] for letter in 'go'}
        self.assertEqual(min(rows['g']), min(rows['o']))
        self.assertEqual(max(rows['g']), max(rows['o']) + 2)

    def test_classic_in_the_game(self):
        shots = []
        for before in ('pixelfont=1\n', 'pixelfont=Classic\n'):
            log, files = build.play(40, lambda log: 'one.bmp' in log or 'panic' in log, pictures=True, settings=before, script='1 fast\n' + keys() + '1010 shot one\n')
            self.assertNotIn('panic', log)
            shots.append(Picture(files['one']))
        pixel, classic = ([p.at(x, y) for x in range(300, 640) for y in range(150, 580)] for p in shots)
        self.assertGreater(sum(a != b for a, b in zip(pixel, classic)), 5000)
        self.assertGreater(classic.count(WHITE), 3000)

    def test_written_with_them(self):
        shots = []
        for before in ('pixelfont=0\n', 'pixelfont=1\n'):
            log, files = build.play(40, lambda log: 'one.bmp' in log or 'panic' in log, pictures=True, settings=before,
                                    script='1 fast\n' + keys() + '1010 shot one\n')
            self.assertNotIn('panic', log)
            shots.append(Picture(files['one']))
        smooth, pixel = ([p.at(x, y) for x in range(560, 720) for y in range(90, 134)] for p in shots)  # "Options"
        self.assertGreater(pixel.count(WHITE), smooth.count(WHITE))
        self.assertGreater(pixel.count(BLACK), 25, 'no shadow')
        self.assertEqual(smooth.count(BLACK), 0)

    def test_shadow(self):
        # Two dots of the screen to the right and down, joined to the letter with no gap at its corners, and one thin dark one on the other sides.
        for font in ('Pixel', 'Classic'):
            log, files = build.play(40, lambda log: 'one.bmp' in log or 'panic' in log, pictures=True, settings='pixelfont=%s\n' % font, script='1 fast\n' + keys() + '1010 shot one\n')
            self.assertNotIn('panic', log)
            p = Picture(files['one'])
            page = [[p.at(x, y) for x in range(300, 530)] for y in range(140, 590)]
            lit = [[min(c) > 200 for c in row] for row in page]
            corners = joined = feet = short = edges = thin = 0
            for y in range(8, 440):
                for x in range(8, 220):
                    if not lit[y][x]:
                        continue
                    if not any(lit[y + j][x + i] for i in range(5) for j in range(5) if i or j):
                        corners, joined = corners + 1, joined + (max(page[y + 1][x + 1]) < 60 and max(page[y + 2][x + 2]) < 60)
                    if lit[y][x - 1] and lit[y][x + 1] and not any(lit[y + j][x + i] for i in range(-6, 3) for j in range(1, 8)):
                        feet, short = feet + 1, short + (max(page[y + 2][x]) < 60 and page[y + 4][x][2] > 80)
                    if lit[y][x + 1] and not any(lit[y + j][x - i] for i in range(1, 8) for j in range(-4, 2)):
                        edges, thin = edges + 1, thin + (min(page[y][x - 1][2], page[y][x - 2][2]) < page[y][x - 5][2] - 25 and page[y][x - 4][2] > 80)
            print(font, corners, joined, feet, short, edges, thin)
            self.assertGreater(min(corners, feet, edges), 20)
            self.assertGreater(joined, corners * 0.9)
            self.assertGreater(short, feet * 0.8)
            self.assertGreater(thin, edges * 0.7)

    def test_midway_without_the_filter(self):
        # Firmer than with it, but not bare dots, which come out of different widths.
        whites, between = [], []
        for before in ('pixelfont=1\nbilinear=0\n', 'pixelfont=1\nbilinear=1\n'):
            log, files = build.play(40, lambda log: 'one.bmp' in log or 'panic' in log, pictures=True, settings=before,
                                    script='1 fast\n' + keys() + '1010 shot one\n')
            self.assertNotIn('panic', log)
            p = Picture(files['one'])
            seen = [min(p.at(x, y)[:2]) for x in range(480, 700) for y in range(150, 580)]  # The names of the options: no red or green behind.
            whites.append(sum(v > 200 for v in seen))
            between.append(sum(90 < v <= 200 for v in seen))
        self.assertGreater(whites[0], whites[1] * 1.2)
        self.assertGreater(between[0], 10)


if __name__ == '__main__':
    unittest.main()
