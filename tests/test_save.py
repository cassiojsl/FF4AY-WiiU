"""Opens Cemu for a few seconds."""
import os
import shutil
import sys
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, 'tools'))
import build

NAMES = 'round over missing outside cut_before cut_between again full read_only kept no_copy halves banner no_folder'.split()


class SaveTest(unittest.TestCase):
    def test_as_the_game_uses_it(self):
        path = build.build_test('save_test', ['tests/save_test.c', 'src/log.c', 'src/save/nand.c', 'src/save/folder.c'])
        saves = os.path.join(build.BUILD, 'saves-test')
        shutil.rmtree(saves, ignore_errors=True)  # What the last run left.
        log = build.play(25, lambda log: 'save test: end' in log, path, saves=saves)
        self.assertEqual([l for l in log.splitlines() if l.startswith('bad ')], [])
        self.assertEqual([l.split()[-1] for l in log.splitlines() if l.startswith('ok ')], NAMES, log)
        self.assertIn('a.bin', os.listdir(saves))
        self.assertFalse(os.path.exists(build.SAVES), 'left on the card')


if __name__ == '__main__':
    unittest.main()
