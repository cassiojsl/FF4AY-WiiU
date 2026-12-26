"""Opens Cemu for a few seconds."""
import os
import sys
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, 'tools'))
import build


class TextTest(unittest.TestCase):
    def test_names_the_wii_u(self):
        path = build.build_test('text_test', ['tests/text_test.c', 'src/log.c', 'src/text.c'])
        log = build.play(30, lambda log: 'text: ok' in log or 'text: failed' in log, path)
        self.assertIn('text: ok', log)


if __name__ == '__main__':
    unittest.main()
