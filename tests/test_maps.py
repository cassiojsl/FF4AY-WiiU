"""What the maps are given, with those of the player's own game. Opens Cemu."""
import os
import re
import shutil
import sys
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path[:0] = [os.path.join(ROOT, 'tools'), os.path.join(ROOT, 'tests')]
import build
import gamefiles

EVENT, IF, GO_TO, GO_TO_ANY, CHOICE = 0x24, 0x3d, 0x3f, 0x40, 0x3b
CAVE, ROOM = ('pro', 3700), ('pro', 3707)
# Those with someone who opens the setup, and what is not to change.
TALKS = [('endA', 1502), ('endA', 1550), ROOM, ('ryd', 1700), ('yan', 1802), ('pal', 6000), ('edg', 701), ('pol', 1101), ('gil', 2900), ('cai', 3101), ('gol', 7900)]
MUSIC = {('yan', 1850): 19, ('endC', 1105): 24, ('edg', 701): 15}
OTHERS = [('pro', 3701), ('endC', 9290), ('yan', 1850), ('endC', 1105)]


def events(data):
    """What is before the events, and them: their 0x24 bytes and their lines."""
    tiles, flags = data[0x25] * data[0x26], data[0x34]
    layers = (flags & 1) + (flags >> 1 & 1)
    if data[0x22] != 0xff:
        layers = 3 if flags & 3 == 3 else 2
    at = 0x36 + tiles * (layers + 1 + (flags >> 3 & 1))
    at += 1 + 4 * data[at]
    head, found = data[:at], []
    for _ in range(data[0x35]):
        event, at, lines = data[at:at + EVENT], at + EVENT, []
        for _ in range(int.from_bytes(event[0x22:], 'big')):
            lines.append(data[at:at + 2 + data[at + 1]])
            at += len(lines[-1])
        found.append((event, lines))
    if at != len(data):
        raise ValueError('the events end at %d of %d' % (at, len(data)))
    return head, found


def jumps(line):
    count, at = {IF: (1, 3), GO_TO: (1, 2), CHOICE: (2, 2), GO_TO_ANY: (line[2] if len(line) > 2 else 0, 3)}.get(line[0], (0, 0))
    return [int.from_bytes(line[at + 2 * i:at + 2 * i + 2], 'big') for i in range(count)], at


def plain(line):
    """A line without where it goes."""
    to, at = jumps(line)
    return line[:at] + line[at + 2 * len(to):] if to else line


class MapsTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.names = list(dict.fromkeys([CAVE] + TALKS + OTHERS))
        cls.before = {n: gamefiles.maps(n[0])[n[1]] for n in cls.names}
        folder = os.path.join(build.SD, 'ff4tay-maps')
        shutil.rmtree(folder, ignore_errors=True)
        os.makedirs(folder)
        for i, name in enumerate(cls.names):
            with open(os.path.join(folder, '%d.map' % i), 'wb') as f:
                f.write(cls.before[name])
        path = build.build_test('maps_test', ['tests/maps_test.c', 'src/log.c', 'src/mods/choices.c', 'src/mods/dungeon.c', 'src/mods/planet.c'])
        cls.log = build.play(40, lambda log: 'maps: done' in log or 'panic' in log, path)
        cls.on, cls.off = {}, {}
        for end, to in (('on', cls.on), ('off', cls.off)):
            for i, name in enumerate(cls.names):
                with open(os.path.join(folder, '%d.%s' % (i, end)), 'rb') as f:
                    to[name] = f.read()
        shutil.rmtree(folder)

    def test_off_nothing_changes(self):
        self.assertEqual(self.off, self.before)
        self.assertEqual(set(re.findall(r'off talk (\d) music (-?\d+)', self.log)), {('0', '-1')})

    def test_others_are_left_alone(self):
        for name in OTHERS:
            self.assertEqual(self.on[name], self.before[name], name)

    def test_music(self):
        got = re.findall(r'map (\d+) on talk \d music (-?\d+)', self.log)
        for i, track in got:
            if self.names[int(i)] in MUSIC:
                self.assertEqual(int(track), MUSIC[self.names[int(i)]])

    def test_the_door(self):
        head, before = events(self.before[CAVE])
        now, after = events(self.on[CAVE])
        self.assertEqual(after[:-1], before)
        event, lines = after[-1]
        like = next(e for e, _ in events(gamefiles.maps('pro')[3701])[1] if e[5] == 4)  # Any of the cave's own.
        self.assertEqual((event[1], event[2], event[5], int.from_bytes(event[0x16:0x18], 'big'), lines), (16, 29, 4, 3707, []))
        self.assertEqual((event[3:6], event[0] >= 0x14, event[0] in {e[0] for e, _ in before}), (like[3:6], True, False))
        self.assertLessEqual(sum(a != b for a, b in zip(head, now)), 5)  # How many events, three tiles and a wall.
        self.assertEqual(len(now), len(head))

    def placed(self, old, new):
        """Where each line of old went, counting what was added before it and not; and what was added."""
        first, last, blocks, at = [], [], [], 0
        for i in range(len(old) + 1):
            first.append(at)
            if at < len(new) and new[at][0] == 0x14 and (i == len(old) or old[i][0] != 0x14):
                start = at
                while [x[0] for x in new[at - 4:at]] != [0x32, 0x2a, 0x16, 0x2a] or at < start + 5:
                    at += 1
                    self.assertLessEqual(at, len(new))
                blocks.append((start, at))
            last.append(at)
            at += 1
        self.assertEqual(at, len(new) + 1)
        self.assertTrue(blocks)
        return first, last, blocks

    def test_who_opens_the_setup(self):
        for name in TALKS:
            with self.subTest(name):
                (head, before), (now, after) = events(self.before[name]), events(self.on[name])
                self.assertEqual((head, len(before)), (now, len(after)))
                opened = 0
                for (event, old), (changed, new) in zip(before, after):
                    self.assertEqual(event[:0x22], changed[:0x22])
                    for line in new:
                        self.assertTrue(all(to <= len(new) for to in jumps(line)[0]))
                    if len(old) == len(new):
                        self.assertTrue(old == new or name == ROOM)
                        continue
                    opened += 1
                    first, last, blocks = self.placed(old, new)
                    for i, line in enumerate(old):  # Each goes where it went, or to what was added before that.
                        if name != ROOM:
                            self.assertEqual(plain(line), plain(new[last[i]]))
                            self.assertEqual(jumps(new[last[i]])[0], [first[to] for to in jumps(line)[0]])
                    for start, end in blocks:
                        self.assertEqual({x[0] for x in new[start + 1:end - 4]} - {0x3d, 0x15}, set())
                        for i in range(start, end):
                            if new[i][0] == IF:
                                self.assertEqual(jumps(new[i])[0], [i + 2])
                self.assertGreater(opened, 0)


if __name__ == '__main__':
    unittest.main()
