"""The table of options and its file, in Cemu for a few seconds."""
import os
import sys
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, 'tools'))
import build


class ChoicesTest(unittest.TestCase):
    def test_choices(self):
        path = build.build_test('choices_test', ['tests/choices_test.c', 'src/log.c', 'src/mods/choices.c'])
        log = build.play(30, lambda log: 'choices: ok' in log or 'choices: failed' in log, path)
        self.assertIn('choices: ok', log)

    def test_file(self):
        path = build.build_test('choices_file_test', ['tests/choices_file_test.c', 'src/log.c', 'src/mods/choices.c', 'src/mods/choices_file.c'])
        log = build.play(30, lambda log: 'choices file: ok' in log or 'choices file: failed' in log, path)
        self.assertIn('choices file: ok', log)


if __name__ == '__main__':
    unittest.main()
