"""The WADs read by the port itself, against what tools/wad.py reads. Opens Cemu."""
import hashlib
import os
import random
import shutil
import sys
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, 'tools'))
import build
from extract import DLC, GAME, MAIN_DOL, own_wads, sort_wads
from wad import read_key

FOLDER = 'ff4tay-wad-test'


class WadConsoleTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.wads = sort_wads(own_wads(ROOT))
        cls.key = read_key(os.path.join(ROOT, 'keys', 'common-key.bin'))
        cls.path = build.build_test('wad_test', ['tests/wad_test.c', 'src/log.c', 'src/load/wad.c', 'src/load/lz.c'])

    def run_orders(self, files, orders):
        """`files`: {name: bytes} beside the orders. Returns the log."""
        folder = os.path.join(build.SD, FOLDER)
        shutil.rmtree(folder, ignore_errors=True)
        os.makedirs(folder)
        listing = os.path.join(build.SD, 'ff4tay-wad-test.txt')
        try:
            for name, data in {'key.bin': self.key, **files}.items():
                with open(os.path.join(folder, name), 'wb') as f:
                    f.write(data)
            with open(listing, 'w', newline='\n') as f:
                f.writelines(o + '\n' for o in orders)
            return build.play(60, lambda log: 'wad: done' in log or 'panic' in log, self.path)
        finally:
            shutil.rmtree(folder, ignore_errors=True)
            if os.path.exists(listing):
                os.remove(listing)

    def read(self, index, body, offset, size):
        part = body[offset:offset + size]
        return 'read %d %d %d %d %s' % (index, offset, size, len(part), hashlib.sha1(part).hexdigest())

    def test_reads_as_the_pc_does(self):
        orders, pick, count = [], random.Random(5), 0
        for title in (GAME, DLC):
            wad = self.wads[title]
            orders += ['open %s/%s.wad' % (FOLDER, title), 'key %s/key.bin' % FOLDER]
            contents = [(index, body) for _, index, _, body in wad.contents(self.key)]
            for index, body in contents:
                orders += [self.read(index, body, 0, len(body) + 10), 'check %d 1' % index]
                count += 1
            for _ in range(100):
                index, body = pick.choice(contents)
                offset = pick.choice([pick.randrange(len(body) + 1), pick.randrange(len(body) // 65536 + 1) * 65536 + pick.randrange(-20, 20)])
                orders.append(self.read(index, body, max(offset, 0), pick.choice([1, 15, 16, 17, 4096, pick.randrange(1, 200000)])))
                count += 1
            orders += ['read 999 0 16 -1 ' + hashlib.sha1(b'').hexdigest()]
            count += 1
            if title == GAME:
                orders.append('unpack 1 ' + MAIN_DOL)
        log = self.run_orders({t + '.wad': w.data for t, w in self.wads.items()}, orders)
        self.assertIn('wad: done, %d reads' % count, log)
        self.assertIn('%s.wad: %s' % (DLC, DLC), log)
        self.assertNotIn('bad:', log)

    def test_damaged(self):
        """A WAD that is cut short, or something else, is told apart at once; a changed one by its check."""
        whole = self.wads[DLC].data
        wrong = bytearray(whole)
        wrong[self.wads[DLC].start + 20] ^= 1
        files = {'cut%d.wad' % n: whole[:n] for n in (0, 10, 40, 3000, self.wads[DLC].start + 5, len(whole) // 2)}
        files.update({'other.wad': b'\x89PNG' + bytes(5000), 'wild.wad': whole[:8] + b'\xff' * 24 + whole[32:], 'wrong.wad': bytes(wrong)})
        log = self.run_orders(files, ['open %s/%s' % (FOLDER, n) for n in files] + ['key %s/key.bin' % FOLDER, 'check 0 0', 'check 2 1'])
        self.assertIn('wad: done', log)
        self.assertNotIn('bad:', log)
        for name in files:
            if name != 'wrong.wad':
                self.assertRegex(log, r'%s: (cut short|not a WAD)' % name)


if __name__ == '__main__':
    unittest.main()
