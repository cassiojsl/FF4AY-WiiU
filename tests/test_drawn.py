"""The words the port draws over two pictures of the game, in Cemu for a few seconds."""
import os
import re
import sys
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, 'tools'))
import build


class DrawnTest(unittest.TestCase):
    def test_words(self):
        path = build.build_test('drawn_test', ['tests/drawn_test.c', 'src/log.c'] + ['src/mods/%s.c' % n for n in ('drawn', 'language', 'choices')])
        log = build.play(30, lambda log: 'drawn: done' in log, path)
        self.assertIn('drawn: done', log)
        changed = [int(n) for n in re.findall(r'(\d+) changed', log)]
        self.assertEqual(changed[:2], [0, 0])  # In a language of the game its own stay,
        self.assertEqual(changed[5], 0)        # and so do the other pictures.
        self.assertEqual(changed[2:4], [200, 200])  # 20 by 10.
        self.assertNotIn('not the same again', log)
        self.assertEqual(log.count('is not as expected'), 2)
        self.assertIn('|.099900000000000000  ..|', log)      # Errou.
        self.assertIn('|.0999000009090000000 ..|', log)     # Fallo.
        self.assertIn('004999999600', log)              # Of the F.


if __name__ == '__main__':
    unittest.main()
