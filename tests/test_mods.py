"""The functions of src/mods the game's code is sent to, in Cemu for a few seconds, and the hooks themselves."""
import os
import sys
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, 'tools'))
import build
import hooks


class ModsTest(unittest.TestCase):
    def test_functions(self):
        path = build.build_test('mods_test', ['tests/mods_test.c', 'src/log.c'] + ['src/mods/%s.c' % n for n in ('choices', 'world', 'battle', 'note')])
        log = build.play(30, lambda log: 'mods: ok' in log or 'mods: failed' in log, path)
        self.assertIn('mods: ok', log)

    def test_hooks_are_read(self):
        self.assertEqual(hooks.read_hooks(['# a\n', '\n', '80001000 | li r0, 0x1 | after | f | 80001010  # why\n']), [('80001000', 'li r0, 0x1', 'after', 'f', '80001010')])
        for bad in ('8000100 | nop | after | f', '80001000 | nop | sometimes | f', '80001000 | nop | after | f\n80001000 | nop | after | g'):
            with self.assertRaises(ValueError):
                hooks.read_hooks(bad.split('\n'))


if __name__ == '__main__':
    unittest.main()
