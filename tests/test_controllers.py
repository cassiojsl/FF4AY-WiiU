"""Opens Cemu for a few seconds."""
import os
import sys
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, 'tools'))
import build

NAMES = 'buttons sticks kinds pro home held order gone active choose clicks'.split()


class ControllersTest(unittest.TestCase):
    def test_as_the_game_knows_them(self):
        path = build.build_test('controllers_test', ['tests/controllers_test.c', 'src/log.c', 'src/os/controllers.c'])
        log = build.play(20, lambda log: 'controllers: end' in log, path)
        self.assertNotIn('bad', log)
        self.assertEqual([l.split()[-1] for l in log.splitlines() if 'ok ' in l], NAMES, log)


if __name__ == '__main__':
    unittest.main()
