"""Opens the port's menu in Cemu, from the title: run tools/build.py first."""
import os
import re
import sys
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, 'tools'))
import build
from bmp import Picture

UP, DOWN, RIGHT, OK, BACK = '2', '1', '4', '100', '200'  # Of a Wii Remote on its side.
TO_THE_PAGE = [(800, OK), (900, UP), (930, UP), (970, OK)]

# The page Picture is the first line. In it: Widescreen, Filter, Saturation, Pixel font, Battle bar.
INTO_PICTURE = (1010, OK)

WHITE, BLACK = (255, 255, 255), (0, 0, 0)


def keys(*pressed):
    return ''.join('%d press %s 6\n' % p for p in TO_THE_PAGE + list(pressed))


def play(pressed, end, before=None, more=''):
    log, files = build.play(40, lambda log: log.count('.bmp') == 3 + more.count('shot') or 'panic' in log, pictures=True, settings=before,
                            script='1 fast\n' + keys(*pressed) + '960 shot title\n1000 shot page\n%d shot end\n' % end + more)
    return log, {name: Picture(path) for name, path in files.items()}


def alike(one, other):
    points = [(x, y) for x in range(0, 1280, 5) for y in range(0, 720, 5)]
    return sum(max(abs(a - b) for a, b in zip(one.at(*p), other.at(*p))) < 24 for p in points) / len(points)


def is_open(picture):
    return picture.at(200, 660) == BLACK  # Beside the window. The title is white there.


class OptionsTest(unittest.TestCase):
    def test_first_start_goes_to_the_title(self):
        # The Wii's asked for Adjust Screen first, which is black at the edges.
        log, files = build.play(30, lambda log: 'first.bmp' in log or 'panic' in log, pictures=True, script='1 fast\n700 shot first\n')
        self.assertNotIn('panic', log)
        self.assertEqual(Picture(files['first']).at(300, 660), WHITE)

    def test_choices_show_at_once(self):
        # Changed there, the page and the title after it are what they are when the game starts with that.
        moves = [INTO_PICTURE, (1055, DOWN), (1070, DOWN), (1100, DOWN)]
        shots = '1190 shot changed\n'
        for before, after in (('widescreen=1\npixelfont=0\n', 'widescreen=0\npixelfont=1\n'), ('widescreen=0\npixelfont=2\n', 'widescreen=1\npixelfont=0\n')):
            log, changed = play([(1040, RIGHT)] + moves + [(1130, OK), (1200, BACK), (1230, BACK)], 1300, before, shots)
            self.assertNotIn('panic', log)
            _, started = play(moves + [(1200, BACK), (1230, BACK)], 1300, after, shots)
            self.assertLess(alike(changed['page'], started['page']), 0.99)  # The letters, before.
            for name in ('changed', 'end'):
                self.assertGreater(alike(changed[name], started[name]), 0.995, name)

    def test_kept_if_closed_right_after(self):
        # From the HOME menu, 10 frames after the change and before the menu would write it.
        log = build.play(40, lambda log: 'log closed' in log or 'panic' in log, settings='widescreen=1\n',
                         script='1 fast\n' + keys(INTO_PICTURE, (1040, RIGHT)) + '1050 home 300 close\n')
        self.assertIn('home: the game waits', log)
        with open(build.SETTINGS_LEFT) as f:
            self.assertIn('widescreen=0\n', f.read())

    def test_a_story_after_a_change(self):
        # On to the flight over the map, which has all there is: a scene, its copy, letters over it.
        story = [(1260, DOWN), (1290, DOWN)] + [(f, OK) for f in (1330, *range(1482, 4080, 330))]
        moves, seen = [INTO_PICTURE, (1055, DOWN), (1070, DOWN), (1100, DOWN)], []
        for before, more in (('widescreen=0\npixelfont=2\n', [(1040, RIGHT), (1130, OK)]), ('widescreen=1\npixelfont=0\n', [])):
            log, pictures = play(sorted(more + moves + [(1200, BACK), (1230, BACK)] + story), 1250, before, '4280 shot scene\n')
            self.assertNotIn('panic', log)
            seen.append(pictures['scene'])
        self.assertGreater(len(seen[0].colors()), 64)
        self.assertGreater(alike(*seen), 0.98)

    def test_filter_shows_at_once(self):
        # On the title's picture: 230 pixels over 920 of ours, so four in a row are the same without the filter.
        log, pictures = play([INTO_PICTURE, (1040, DOWN), (1070, OK), (1100, BACK), (1130, BACK)], 1190)
        self.assertNotIn('panic', log)
        steps = []
        for name in ('title', 'end'):
            rows = [[pictures[name].at(x, y) for x in range(320, 960)] for y in range(60, 360, 9)]
            steps.append(sum(row[i - 1] != row[i] != row[i + 1] for row in rows for i in range(1, len(row) - 1)))
        self.assertLess(steps[0] * 5, steps[1])

    def test_choose_and_leave(self):
        # Widescreen with a side, the filter with OK, then up: past the first to Back, the battle bar and the pixel font. Back, and up to Done.
        log, pictures = play([INTO_PICTURE, (1040, RIGHT), (1070, DOWN), (1100, OK), (1130, UP), (1160, UP), (1175, UP), (1190, UP), (1220, OK), (1235, DOWN), (1250, DOWN), (1280, OK),
                              (1310, UP), (1340, OK)], 1380, more='1300 shot main\n')
        self.assertNotIn('panic', log)
        self.assertEqual(log.count('options: open'), 1)
        self.assertEqual(log.count('options: closed'), 1)
        for line in ('widescreen: Off', 'filter: Bilinear', 'pixelfont: Pixel'):
            self.assertIn(line + '\n', log)
        self.assertEqual([is_open(pictures[name]) for name in ('title', 'page', 'main', 'end')], [False, True, True, False])
        with open(build.SETTINGS_LEFT) as f:
            left = f.read()
        for line in ('widescreen=0', 'filter=Bilinear', 'pixelfont=Pixel'):
            self.assertIn('\n' + line + '\n', left)

    def test_battle_bar_only_in_widescreen(self):
        # In 4:3 neither OK nor a side changes it; then widescreen is turned on, and a side does.
        down = lambda at: [(at + 15 * i, DOWN) for i in range(4)]
        log, _ = play([INTO_PICTURE, *down(1040), (1100, OK), (1120, RIGHT)] + [(1140 + 15 * i, UP) for i in range(4)] + [(1200, RIGHT), *down(1220), (1280, RIGHT)],
                      1320, 'widescreen=0\nbattlebar=Extended\n', '1130 shot closed\n')
        self.assertNotIn('panic', log)
        self.assertEqual(re.findall('(widescreen|battlebar): (.*)', log), [('widescreen', 'On'), ('battlebar', 'Original')])

    def test_back_leaves_and_changes_nothing(self):
        log, pictures = play([INTO_PICTURE, (1040, DOWN), (1070, BACK), (1100, BACK), (1130, DOWN)], 1170)
        self.assertIn('options: closed', log)
        self.assertNotRegex(log, '(widescreen|filter|pixelfont): ')
        self.assertFalse(is_open(pictures['end']))

    def test_adjust_screen_is_a_line_of_the_page(self):
        # The one before Done. There, down to Done; then the page is back, and closes to a title menu without that entry.
        log, pictures = play([(1010, UP), (1040, UP), (1070, OK), (1300, DOWN), (1330, DOWN), (1360, DOWN), (1390, OK), (1650, BACK)],
                             1700, more='1280 shot adjust\n1640 shot back\n')
        self.assertNotIn('panic', log)
        self.assertEqual(pictures['adjust'].at(4, 4), BLACK)
        self.assertEqual([is_open(pictures[name]) for name in ('back', 'end')], [True, False])
        self.assertEqual(log.count('options: open'), 2)
        self.assertEqual(log.count('options: closed'), 2)

    def test_no_flash_around_adjust_screen(self):
        # The page is black behind, and so is Adjust Screen: nothing of the white title shows on the way, or on the way back.
        frames = [*range(1069, 1086), *range(1169, 1186)]
        order = [(1010, UP), (1040, UP), (1070, OK), (1170, BACK)]
        log, files = build.play(40, lambda log: log.count('.bmp') == len(frames) or 'panic' in log, pictures=True,
                                script='1 fast\n' + keys(*order) + ''.join('%d shot f%d\n' % (f, f) for f in frames))
        self.assertNotIn('panic', log)
        self.assertEqual({name for name, path in files.items() if Picture(path).at(20, 360) != BLACK}, set())  # Beside both windows
        self.assertGreater(len({Picture(path).data for path in files.values()}), 1)

    def test_the_page_is_in_the_middle(self):
        for before in ('widescreen=1\n', 'widescreen=0\n'):
            _, pictures = play([], 1010, before)
            page = pictures['page']
            changed = [x for x in range(1280) if any(page.at(x, y) != BLACK for y in range(60, 660, 3))]
            self.assertAlmostEqual((changed[0] + changed[-1]) / 2, 640, delta=8)


if __name__ == '__main__':
    unittest.main()
