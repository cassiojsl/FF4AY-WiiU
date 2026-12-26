"""Opens Cemu for a few seconds."""
import os
import shutil
import sys
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, 'tools'))
import build
from extract import DLC, GAME, own_wads, sort_wads


class ContentTest(unittest.TestCase):
    def test_reads_the_contents(self):
        path = build.build_test('content_test', ['tests/content_test.c', 'src/log.c', 'src/cnt/content.c', 'src/load/wad.c'])
        wads, folder = sort_wads(own_wads(ROOT)), os.path.join(build.SD, 'ff4tay-content')
        os.makedirs(folder, exist_ok=True)
        try:
            shutil.copy(wads[GAME].path, os.path.join(folder, 'game.wad'))
            shutil.copy(wads[DLC].path, os.path.join(folder, 'dlc.wad'))
            shutil.copy(os.path.join(ROOT, 'keys', 'common-key.bin'), os.path.join(folder, 'key.bin'))
            log = build.play(30, lambda log: 'content: ok' in log or 'content: failed' in log, path)
        finally:
            shutil.rmtree(folder)
        self.assertIn('content: ok', log)


if __name__ == '__main__':
    unittest.main()
