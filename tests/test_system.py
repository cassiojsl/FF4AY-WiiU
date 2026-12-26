"""Opens Cemu for a few seconds."""
import os
import sys
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, 'tools'))
import build


class SystemTest(unittest.TestCase):
    def test_threads_and_clocks(self):
        path = build.build_test('system_test', ['tests/system_test.c', 'src/log.c', 'src/enter.S'] + ['src/os/%s.c' % n for n in ('thread', 'shadow', 'time', 'stop')])
        log = build.play(20, lambda log: 'system: ok' in log or 'system: failed' in log, path)
        self.assertIn('system: ok', log)


if __name__ == '__main__':
    unittest.main()
