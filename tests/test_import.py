"""The save that a Wii put on the SD card, taken into the port's own: python -m unittest tests.test_import. Opens Cemu."""
import hashlib
import os
import random
import shutil
import struct
import sys
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path[:0] = [os.path.join(ROOT, 'tools'), os.path.join(ROOT, 'tests')]
import build
from bmp import Picture
from extract import own_wads
from test_play_save import LOAD
from wad import aes

KEY, GAME = bytes(i * 7 + 3 for i in range(16)), 0x0001000157463445
HEADER_IV, BLANK = bytes.fromhex('216712e6aa1f689f95c5a22324dc6a98'), bytes.fromhex('0e65378199be4517ab06ec22451a5793')
SIZES = {'system.bin': 0x200, 'savesus.bin': 0x3C00, **{'save%d.bin' % i: 0x7000 for i in range(15)}}


def saves(seed=1, empty=False):
    chance = random.Random(seed)
    return {name: bytes(size) if empty else chance.randbytes(size) for name, size in SIZES.items()}


def export(files, key=KEY, title=GAME, banner=None, folders=()):
    """As a Wii writes data.bin, but for the signature at its end, which nobody without a Wii's own key can make."""
    banner = banner or random.Random(9).randbytes(0xBAA0)
    head = lambda md5: struct.pack('>QIBB16sH', title, len(banner), 0x34, 0, md5, 0) + banner.ljust(0xF0A0, b'\0')
    out = aes(key, HEADER_IV, head(hashlib.md5(head(BLANK)).digest()), True)
    body = b''
    for name in folders:
        body += struct.pack('>IIBBB64s5x16s32x', 0x03adf17e, 0, 0x3f, 0, 2, name.encode(), bytes(16))
    for i, (name, data) in enumerate(files.items()):
        size = data if isinstance(data, int) else len(data)
        body += struct.pack('>IIBBB64s5x16s32x', 0x03adf17e, size, 0x3c, 0, 1, name.encode(), bytes([i]) * 16)
        if not isinstance(data, int):
            body += aes(key, bytes([i]) * 16, data + bytes(-len(data) % 64), True)
    out += struct.pack('>8I64sQ6x18x', 0x70, 0x426B0001, 1, len(files) + len(folders), len(body), 0, 0, len(body) + 0x3C0, b'', title)
    return out + body + bytes(0x3C0)


class ImportTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        folder, cls.good, cls.banner = os.path.join(build.SD, 'ff4tay-import'), saves(), random.Random(9).randbytes(0xBAA0)
        whole = export(cls.good)
        full = {**saves(2, True), 'save3.bin': saves(2)['save3.bin'], 'system.bin': bytes(0x200)}
        first_file = 0xF0C0 + 0x80
        cls.cases = {  # name: (the export, what the port had before, what comes out)
            'whole': (whole, {}, 'done'),
            'over empty ones': (whole, saves(2, True), 'done'),
            'saved before': (whole, full, 'not wanted'),
            'quicksave before': (whole, {**saves(2, True), 'savesus.bin': saves(2)['savesus.bin']}, 'not wanted'),
            'cut in half before': (whole, {**full, 'importing': b'1'}, 'done'),
            'a folder in it': (export(cls.good, folders=['nothing']), {}, 'done'),
            'another key': (export(cls.good, bytes(16)), {}, 'refused'),
            'another title': (export(cls.good, title=GAME + 1), {}, 'refused'),
            'a way out': (export({**cls.good, '../x': bytes(64)}), {}, 'refused'),
            'a name too long': (export({**cls.good, 'x' * 64: bytes(64)}), {}, 'refused'),
            'an odd name': (export({**cls.good, 'save15.bin': bytes(0x7000)}), {}, 'refused'),
            'absurd size': (export({**cls.good, 'save0.bin': 0xFFFFFFC0}), {}, 'refused'),
            'wrong size': (export({**cls.good, 'save0.bin': bytes(0x6000)}), {}, 'refused'),
            'no way to put one': (whole, {'save5.bin/x': b'1'}, 'half'),
            'nothing in it': (b'', {}, 'refused'),
            'only empty ones': (export(saves(2, True)), {}, 'refused'),
        }
        for cut in (100, 0xF0C0, 0xF0C0 + 0x40, first_file + 0x20, first_file + 0x300, len(whole) - 0x3C0 - 64, len(whole) - 1):
            cls.cases['cut at %#x' % cut] = whole[:cut], {}, 'refused'
        shutil.rmtree(folder, ignore_errors=True)
        try:
            for i, (data, before, _) in enumerate(cls.cases.values()):
                os.makedirs(os.path.join(folder, str(i)))
                for name, content in {'../%d.bin' % i: data, **before}.items():
                    os.makedirs(os.path.dirname(os.path.join(folder, str(i), name)), exist_ok=True)
                    with open(os.path.join(folder, str(i), name), 'wb') as f:
                        f.write(content)
            path = build.build_test('import_test', ['tests/import_test.c', 'src/log.c', 'src/save/folder.c', 'src/save/import.c'])
            cls.log = build.play(30, lambda log: 'import: end' in log, path)
            cls.after = {}
            for i, name in enumerate(cls.cases):
                here = os.path.join(folder, str(i))
                cls.after[name] = {n: open(os.path.join(here, n), 'rb').read() for n in os.listdir(here) if os.path.isfile(os.path.join(here, n))}, os.listdir(os.path.join(here, 'tmp'))
        finally:
            shutil.rmtree(folder, ignore_errors=True)

    def test_all(self):
        for i, (name, (_, before, wanted)) in enumerate(self.cases.items()):
            with self.subTest(name):
                self.assertIn('import %d: %s' % (i, wanted), self.log)
                files, left = self.after[name]
                if wanted == 'half':  # To be done again: the port does not go on with a part of it.
                    self.assertIn('importing', files)
                    continue
                self.assertEqual(left, [])
                expected = {'banner.bin': self.banner, **self.good} if wanted == 'done' else before
                self.assertEqual({n: d for n, d in files.items() if not n.endswith(('.bad', '.bad2'))}, expected)


class ImportInTheGameTest(unittest.TestCase):
    """With the save of tests/test_play_save.py, in an export made with the Wii's own key. Run tools/build.py first."""
    @classmethod
    def setUpClass(cls):
        cls.folder = os.path.join(build.SD, 'ff4tay-import-test')
        cls.files = {}
        source = os.path.join(build.CEMU, 'saves-play')
        if not os.path.isfile(os.path.join(source, 'save0.bin')):
            raise unittest.SkipTest('run tests.test_play_save first')
        for name in ['banner.bin', *SIZES]:
            with open(os.path.join(source, name), 'rb') as f:
                cls.files[name] = f.read()
        with open(os.path.join(ROOT, 'keys', 'sd-key.bin'), 'rb') as f:
            cls.key = f.read(16)
        cls.data = export({n: cls.files[n] for n in SIZES}, cls.key, banner=cls.files['banner.bin'])

    def tearDown(self):
        shutil.rmtree(self.folder, ignore_errors=True)

    def start(self, key, script, last, data=None):
        shutil.rmtree(self.folder, ignore_errors=True)
        os.makedirs(self.folder)
        for path in own_wads(ROOT) + [os.path.join(ROOT, 'keys', 'common-key.bin')] + [os.path.join(ROOT, 'keys', 'sd-key.bin')] * key:
            shutil.copy(path, self.folder)
        with open(os.path.join(self.folder, 'data.bin'), 'wb') as f:
            f.write(data or self.data)
        saves = os.path.join(build.CEMU, 'saves-import')
        shutil.rmtree(saves, ignore_errors=True)
        log, files = build.play(40, lambda log: last + '.bmp' in log or 'panic' in log, pictures=True, script='1 fast\n0 folder ff4tay-import-test\n' + script, saves=saves)
        self.assertNotIn('panic', log)
        with open(os.path.join(self.folder, 'data.bin'), 'rb') as f:
            self.assertEqual(f.read(), data or self.data)
        return log, files, {n: open(os.path.join(saves, n), 'rb').read() for n in SIZES}

    def test_goes_on_from_it(self):
        log, files, after = self.start(True, '\n'.join(LOAD) + '\n1700 shot loaded\n', 'loaded')
        self.assertIn("taken from the Wii's", log)
        self.assertNotIn('screen: There is a save', log)
        self.assertEqual(after['save0.bin'], self.files['save0.bin'])
        self.assertGreater(len(Picture(files['loaded']).colors()), 40)  # The map, not the title or a window.

    def test_without_the_key(self):
        log, _, after = self.start(False, '0 answer b\n700 shot title\n', 'title')
        self.assertIn('screen: There is a save of a Wii', log)
        self.assertFalse(any(after['save0.bin']))

    def test_damaged(self):
        log, _, after = self.start(True, '0 answer a\n700 shot title\n', 'title', self.data[:-1])
        self.assertIn('screen: The save of the Wii could not be copied: it is cut short.', log)
        self.assertFalse(any(after['save0.bin']))


if __name__ == '__main__':
    unittest.main()
