"""tools/build.py's play() gives the player's own settings back, even if Cemu does not start."""
import os
import sys
import tempfile
import unittest
from unittest import mock

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, 'tools'))
import build


class PlayTest(unittest.TestCase):
    def test_settings_come_back(self):
        with tempfile.TemporaryDirectory() as card:
            ini, script = os.path.join(card, 'ff4tay.ini'), os.path.join(card, 'ff4tay-test.txt')
            with open(ini, 'w') as f:
                f.write('widescreen=0\n')
            with mock.patch.multiple(build, SETTINGS=ini, SCRIPT=script, LOG=os.path.join(card, 'ff4tay.log'), SHOTS=os.path.join(card, 'ff4tay-*.bmp'),
                                     Hidden=mock.Mock(side_effect=OSError)):
                self.assertRaises(OSError, build.play, 1, script='1 fast\n', settings='widescreen=1\n')
            with open(ini) as f:
                self.assertEqual(f.read(), 'widescreen=0\n')
            self.assertFalse(os.path.exists(script))


if __name__ == '__main__':
    unittest.main()
