"""What is handed out: only our program, our words and the licences. Run tools/build.py first."""
import os
import re
import sys
import unittest
import zipfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path[:0] = [os.path.join(ROOT, 'tools'), os.path.join(ROOT, 'tests')]
import build
import package


def read(*path):
    with open(os.path.join(ROOT, *path), 'rb') as f:
        return f.read()


class PackageTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.good, cls.rpx = read('build', 'ff4tay.wuhb'), read('build', 'ff4tay.rpx')
        cls.others = package.translations()

    def refused(self, files, why):
        with self.assertRaisesRegex(package.Refused, why):
            package.check_files(files)

    def test_program(self):
        package.check_program(self.good, self.rpx, self.others)
        with self.assertRaisesRegex(package.Refused, 'another program'):
            package.check_program(self.good, self.rpx[:-1] + b'x', self.others)
        with self.assertRaisesRegex(package.Refused, 'more than the program'):
            package.check_program(self.good + bytes(200000), self.rpx, self.others)
        with self.assertRaisesRegex(package.Refused, 'not a text of ours'):
            package.check_program(self.good, self.rpx, {**self.others, 'translations/spanish/save0.bin': b''})

    def test_keys_in_the_program(self):
        """Its parts are packed in the file, so they are looked at unpacked."""
        for name in ('common-key.bin', 'sd-key.bin'):
            with self.assertRaisesRegex(package.Refused, 'a key'):
                package.check_parts([b'abc' + read('keys', name)[:16]])
        content = max(package.contents(), key=len)
        with self.assertRaisesRegex(package.Refused, 'contents'):
            package.check_parts([b'abc' + content[len(content) // 2:][:0x10000]])

    def test_whose_computer(self):
        """A library may keep where it was compiled, with the name of whoever did it."""
        path = b'C:/Users/' + b'someone/lib/a.cpp\0'
        with self.assertRaisesRegex(package.Refused, 'a folder of someone'):
            package.check_parts([b'abc' + path])
        without = build.without_homes(b'abc' + path + b'def')
        self.assertEqual(without, b'abc' + bytes(b'.' * 16) + b'/lib/a.cpp\0def')
        package.check_parts([without])
        package.check_parts(package.parts())

    def test_game_in_the_program(self):
        """The check itself is that of tests/test_recipe.py: here, that it is made, and that a failure stops the package."""
        self.assertTrue(package.is_blank())

    def test_what_is_the_players(self):
        wad = next(n for n in os.listdir(ROOT) if n.lower().endswith('.wad'))
        with open(os.path.join(ROOT, wad), 'rb') as f:
            start = f.read(4096)
        self.refused({'a/readme.txt': start}, 'a WAD')
        self.refused({'a/game.wad': b'x'}, 'a WAD')
        for name in ('common-key.bin', 'sd-key.bin'):
            self.refused({'a/notes.txt': b'abc' + read('keys', name)[:16] + b'def'}, 'a key')
        for name in ('save0.bin', 'savesus.bin', 'system.bin', 'data.bin', 'common-key.bin', 'keys.bin'):
            self.refused({'a/' + name: b'x'}, 'only the player')
        package.check_files({'a/readme.txt': b'Put save0.bin there.'})

    def test_credits(self):
        """Each licence the README names goes along, and each that goes along is in it."""
        ours = {name for name in package.FILES if name.startswith('licen') or name == 'LICENSE.txt'}
        named = set(re.findall(r'`(LICENSE\.txt|licenses/[a-z0-9-]+\.txt)`', read('README.md').decode()))
        self.assertEqual(named, ours)
        for name in ours:
            self.assertGreater(os.path.getsize(os.path.join(*package.FILES[name])), 100, name)

    def test_zip(self):
        path = package.make()
        with zipfile.ZipFile(path) as z:
            names = z.namelist()
            self.assertEqual(z.read('wiiu/apps/ff4tay/ff4tay.wuhb'), self.good)
        for wanted in ('INSTALL.txt', 'README.txt', 'LICENSE.txt', 'licenses/curl.txt', 'licenses/mbedtls.txt', 'licenses/brotli.txt', 'licenses/zlib.txt', 'licenses/im3d-shaders.txt',
                       'licenses/font.txt', 'licenses/pixel-font.txt', 'licenses/libmocha.txt'):
            self.assertIn('wiiu/apps/ff4tay/' + wanted, names)
        self.assertEqual([n for n in names if not n.startswith('wiiu/apps/ff4tay/')], [])


if __name__ == '__main__':
    unittest.main()
