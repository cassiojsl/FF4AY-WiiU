"""Opens Cemu for a few seconds."""
import os
import sys
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, 'tools'))
import build


class TexturesTest(unittest.TestCase):
    def test_kept_until_they_change(self):
        path = build.build_test('textures_test', ['tests/textures_test.c', 'src/log.c', 'src/gx/texture_decode.c', 'src/gx/textures.c', 'src/gx/vertices.c'])
        log = build.play(30, lambda log: 'textures: ok' in log or 'textures: failed' in log, path)
        self.assertIn('textures: ok', log)


if __name__ == '__main__':
    unittest.main()
