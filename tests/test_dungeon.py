"""The new Challenge Dungeon of The Crystals, made from the player's own copy. Opens Cemu."""
import hashlib
import os
import re
import shutil
import struct
import sys
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path[:0] = [os.path.join(ROOT, 'tools'), os.path.join(ROOT, 'tests')]
import build
import gamefiles

# What tools/crystals_dungeon.py of ff4tay-recomp makes of each: the first 32 digits of its SHA-256, and its bytes.
WANTED = {
    9000: ('28ed3c3ed869090c2a1f9c8898cdd007', 3977),
    9001: ('a77f34e63549d61d9e8c124ebf367cfd', 4578),
    9002: ('b0251ac9e08d61fc78008ac376d93f3f', 7263),
    9003: ('c7a760681dc3bc696260f3caab785160', 5824),
    9004: ('d23a5db1f565b5bee954e441740fc425', 3900),
    9005: ('840d340efcd03ecdc9e23b1b7df439cd', 9542),
    9102: ('39a2ee71c9535aff7aa741c5fca16263', 1253),
    9103: ('97bad41b54793244362c0cffa96a100a', 4117),
    9290: ('caa863a4d3e6bda0fad4acb12c4caeb9', 5017)}
OTHERS = [9010, 9101, 9300]
FIRST_TEXT, FIRST_FORMATION, NEW_FORMATIONS, PIECE = 1900, 910, 7, 24


def texts(data):
    found, at = [], 0
    while at < len(data):
        size = struct.unpack_from('>H', data, at)[0]
        found.append(data[at + 2:at + 2 + size])
        at += 2 + size
    return found


class DungeonTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        files, maps = gamefiles.files('endC'), gamefiles.maps('endC')
        folder = os.path.join(build.SD, 'ff4tay-dungeon')
        shutil.rmtree(folder, ignore_errors=True)
        os.makedirs(folder)
        cls.message = files['fld/message.dat']
        cls.form = next(f['btl/form.bin'] for f in (files, gamefiles.files('pro')) if 'btl/form.bin' in f)
        cls.numbers = list(WANTED) + OTHERS
        cls.before = {n: maps[n] for n in cls.numbers}
        for name, data in [('message', cls.message), ('form', cls.form)] + [(str(i), maps[n]) for i, n in enumerate(cls.numbers)]:
            with open(os.path.join(folder, name), 'wb') as f:
                f.write(data)
        path = build.build_test('dungeon_test', ['tests/dungeon_test.c', 'src/log.c', 'src/mods/choices.c'])
        cls.log = build.play(40, lambda log: 'dungeon: done' in log or 'panic' in log, path)

        def read(name):
            with open(os.path.join(folder, name), 'rb') as f:
                return f.read()
        cls.new_message, cls.new_form = read('message.new'), read('form.new')
        cls.on, cls.off = ({n: read('%d.%s' % (i, end)) for i, n in enumerate(cls.numbers)} for end in ('on', 'off'))
        shutil.rmtree(folder)

    def test_maps(self):
        self.assertEqual({n: (hashlib.sha256(self.on[n]).hexdigest()[:32], len(self.on[n])) for n in WANTED}, WANTED)
        self.assertNotIn('too long', self.log)

    def test_the_rest_is_left_alone(self):
        self.assertEqual(self.off, self.before)
        self.assertEqual({n: self.on[n] for n in OTHERS}, {n: self.before[n] for n in OTHERS})
        self.assertEqual(re.findall(r'(\S+) (on|off) (made|left)', self.log), [
            ('fld/message.dat', 'off', 'left'), ('btl/form.bin', 'off', 'left'), ('itemname.dat', 'off', 'left'),
            ('fld/message.dat', 'on', 'made'), ('btl/form.bin', 'on', 'made'), ('itemname.dat', 'on', 'left')])

    def test_texts(self):
        old, new = texts(self.message), texts(self.new_message)
        self.assertEqual(len(old), len(new))
        changed = [i for i in range(len(old)) if old[i] != new[i]]
        self.assertEqual(changed, list(range(FIRST_TEXT * 3, changed[-1] + 1)))
        self.assertFalse(any(old[i] for i in changed))  # They were empty.
        self.assertIn('Fight the guardian?', {new[i].decode('utf-16-be') for i in changed})
        self.assertEqual(len(changed) % 3, 0)

    def test_formations(self):
        old, new = (struct.unpack('<1024H', f[:2048]) for f in (self.form, self.new_form))
        self.assertEqual([i for i in range(1024) if old[i] != new[i]], list(range(FIRST_FORMATION, FIRST_FORMATION + NEW_FORMATIONS)))
        self.assertEqual(self.new_form[2048:len(self.form)], self.form[2048:])
        at = new[FIRST_FORMATION]
        self.assertEqual(self.new_form[at:at + 16], struct.pack('<B3HB3HBB', 2, 500, 0, 52, 0, 501, 64, 8, 0, 0))

    def test_no_piece_of_the_game(self):
        # The program has the changes: none may be a piece of a map. The plain ones, of a few values, say nothing.
        pieces = set()
        for data in gamefiles.maps('endC').values():
            pieces |= {data[i:i + PIECE] for i in range(len(data) - PIECE + 1)}
        with open(os.path.join(ROOT, 'src', 'mods', 'dungeon_maps.h')) as f:
            ours = re.findall(r'map_(\d+)\[\] = \{(.*?)\};', f.read(), re.S)
        self.assertEqual({int(n) for n, _ in ours}, set(WANTED))
        for number, listed in ours:
            data = bytes(int(n) for n in listed.replace('\n', ' ').split(',') if n.strip())
            found = [i for i in range(len(data) - PIECE + 1) if len(set(data[i:i + PIECE])) > 5 and data[i:i + PIECE] in pieces]
            self.assertEqual(found, [], number)


if __name__ == '__main__':
    unittest.main()
