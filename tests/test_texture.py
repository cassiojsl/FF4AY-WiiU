"""Opens Cemu for a few seconds."""
import os
import sys
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, 'tools'))
import build


class TextureTest(unittest.TestCase):
    def test_every_format(self):
        path = build.build_test('texture_test', ['tests/texture_test.c', 'src/log.c', 'src/gx/texture_decode.c'])
        log = build.play(30, lambda log: 'texture: ok' in log or 'texture: failed' in log, path)
        self.assertIn('texture: ok', log)


if __name__ == '__main__':
    unittest.main()
