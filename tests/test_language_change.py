"""The language changed in the menu, with the game going on: run tools/build.py first. Opens Cemu."""
import os
import re
import sys
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path[:0] = [os.path.join(ROOT, 'tools'), os.path.join(ROOT, 'tests')]
import build
import test_settings_screen as story
from bmp import Picture
from test_options import OK, UP, alike, keys
from test_play_save import A

NAMES = ['English', 'French', 'Japanese', 'Spanish', 'Portuguese']  # As in the page.


def title(before, after):
    """The language chosen at the title. Then the title, the tales, one's summary and what is said as it begins."""
    presses = [(1010, UP), (1030, UP), (1050, UP), (1070, OK)] + [(1095 + 20 * i, '1') for i in range(NAMES.index(after))] + [(1200, OK), (1230, '200'), (1260, '200')]
    orders = keys(*presses).splitlines() + ['1220 shot page', '1330 shot title'] + ['%d press 2 6' % t for t in (1340, 1360)]
    orders += ['1400 pad %s 6' % A, '1600 shot tales', '1610 pad %s 6' % A, '1750 shot tale'] + ['%d pad %s 6' % (t, A) for t in range(1800, 3600, 50)]
    orders += ['%d shot said%d' % (t, t) for t in range(2425, 3600, 300)] + ['3601 shot end']
    orders.sort(key=lambda o: int(o.split()[0]))
    log, files = build.play(55, lambda log: 'end.bmp' in log or 'panic' in log, pictures=True, settings='language=%s\n' % before, script='1 fast\n' + '\n'.join(orders) + '\n')
    return log, {n: Picture(p) for n, p in files.items()}


class ChangeTest(unittest.TestCase):
    def as_started(self, changed, started, names):
        for name in names:
            print(name, round(alike(changed[name], started[name]), 4))
        for name in names:
            self.assertGreater(alike(changed[name], started[name]), 0.995, name)

    def whole(self, log):
        for right, all_ in re.findall(r'language: (\d+) of (\d+) tables', log):
            self.assertEqual(right, all_)

    def at_the_title(self, before, after):
        log, changed = title(before, after)
        self.assertNotIn('panic', log)
        self.assertIn('language: now %s' % after, log)
        self.whole(log)
        _, started = title(after, after)
        self.as_started(changed, started, [n for n in started if n != 'end'])

    def test_english_to_portuguese(self):
        self.at_the_title('English', 'Portuguese')

    def test_portuguese_to_japanese(self):
        self.at_the_title('Portuguese', 'Japanese')

    def test_japanese_to_spanish(self):
        self.at_the_title('Japanese', 'Spanish')

    def test_spanish_to_french(self):
        self.at_the_title('Spanish', 'French')

    def test_portuguese_to_english(self):
        self.at_the_title('Portuguese', 'English')

    def test_again_and_again(self):
        # Down the page and up, choosing each: the last is as if nothing had gone before, and the memory is enough.
        steps = [('1', i) for i in range(1, 5)] + [('2', i) for i in range(3, -1, -1)] + [('1', i) for i in range(1, 5)]
        presses, at = [(1010, UP), (1030, UP), (1050, UP), (1070, OK)], 1100
        for way, _ in steps:
            presses += [(at, way), (at + 20, OK)]
            at += 45
        orders = keys(*presses, (at, '200'), (at + 30, '200')).splitlines() + ['%d shot title' % (at + 100), '%d pad %s 6' % (at + 110, A), '%d shot tales' % (at + 300)]
        shown = []
        for before in ('English', 'Portuguese'):
            if before == 'Portuguese':  # Only the way there and back, with nothing chosen.
                orders = [o for o in orders if not (o.split()[1] == 'press' and o.split()[2] == OK and 1100 < int(o.split()[0]) < at)]
            log, files = build.play(55, lambda log: 'tales.bmp' in log or 'panic' in log, pictures=True, settings='language=%s\n' % before, script='1 fast\n' + '\n'.join(orders) + '\n')
            self.assertNotIn('panic', log)
            if before == 'English':
                self.assertEqual(re.findall('language: now (\\w+)', log), [NAMES[i] for _, i in steps])
                self.whole(log)
            shown.append({n: Picture(p) for n, p in files.items()})
        self.as_started(*shown, ['title', 'tales'])

    def test_descriptions(self):
        # In Gameplay, put and taken away at once.
        presses = [(1010 + 20 * i, '1') for i in range(3)] + [(1080, OK)] + [(1100 + 20 * i, '1') for i in range(5)] + [(1210, OK), (1250, OK), (1290, '200'), (1310, '200')]
        log = build.play(40, lambda log: 'options: closed' in log or 'panic' in log, script='1 fast\n' + keys(*presses))
        self.assertEqual(log.count('language: 3 of 3 tables read again'), 2)
        for table in ('bands', 'commands', 'spells'):
            self.assertEqual(len(re.findall('texts: %s: [1-9]' % table, log)), 1)

    def in_a_story(self, before, after):
        # Settings, Options, Language; then back out to the game's menu, its items and its magic, and the map.
        story.make_story()
        moves = [story.DOWN] * 5 + [story.OK, story.UP, story.UP, story.OK] + [story.DOWN] * NAMES.index(after) + [story.OK]
        after_it = [story.BACK, story.BACK, None, None, story.BACK, None, None, story.UP, story.UP, story.UP, story.OK, None, None, story.BACK, None, None]
        n = len(moves)
        shots = [(story.at(n + 3), 'settings'), (story.at(n + 6), 'menu'), (story.at(n + 12), 'inside'), (story.at(n + 15), 'again')]
        log, changed = story.play('a', 'language=%s\n' % before, moves + after_it, shots)
        self.assertNotIn('panic', log)
        self.assertIn('language: now %s' % after, log)
        self.whole(log)
        _, started = story.play('b', 'language=%s\n' % after, moves + after_it, shots)
        self.as_started(changed, started, [name for _, name in shots])
        hint = [[p['menu'].at(x, y) for y in range(550, 584) for x in range(920, 1050)] for p in (changed, started)]
        self.assertGreater(len(set(hint[0])), 8)  # The button for the phase of the moon, a picture.
        self.assertEqual(*hint)

    def test_in_a_story(self):
        self.in_a_story('English', 'Portuguese')

    def test_in_a_story_back(self):
        self.in_a_story('Spanish', 'English')


if __name__ == '__main__':
    unittest.main()
