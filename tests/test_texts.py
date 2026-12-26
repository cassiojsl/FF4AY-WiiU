"""The new descriptions: run tools/build.py first. Opens Cemu."""
import os
import sys
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path[:0] = [os.path.join(ROOT, 'tools'), os.path.join(ROOT, 'tests')]
import make_texts
from test_mods_play import copy, play
from test_play_save import A, LOAD, X, alike
from test_settings_screen import make_story

DOWN = '100'


class FilesTest(unittest.TestCase):
    def test_they_fit(self):
        for name, least in (('bands', 80), ('commands', 40), ('spells', 80), ('bands_catalog', 80)):
            with open(os.path.join(make_texts.TO, name + '.txt'), encoding='utf-8') as f:
                self.assertGreater(len(make_texts.check(name, f.read())), least)

    def test_what_is_refused(self):
        for text, why in (('[A]\none; two', 'something else'), ('[A]\n1\n2\n3', 'too many'), ('[A]\n' + 'x' * 128, 'too long'), ('[A]\nx\n# Original: y', 'a comment'),
                          ('[A]\nx\n[A]\ny', 'twice'), ('x', 'before any'), ('[A]', 'without a text')):
            with self.assertRaisesRegex(ValueError, why):
                make_texts.check('bands', text)


class PlayTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        make_story()

    def magic(self, settings):
        """The menu, Magic, Ceodore, White Magic: its first spell."""
        orders = ['1700 pad %s 6' % X, '1800 pad %s 6' % DOWN, '1840 pad %s 6' % A, '1900 pad %s 6' % A, '1980 pad %s 6' % A, '2080 shot spell']
        return play(LOAD + orders, 'spell', settings, copy('texts'))

    def test_a_spell(self):
        old, before = self.magic('')
        new, after = self.magic('descriptions=1\n')
        self.assertNotIn('texts:', old)
        for name in ('spells', 'commands', 'bands'):
            self.assertRegex(new, r'texts: %s: [1-9]\d+ of' % name)
        self.assertLess(alike(before['spell'], after['spell'])[0], 0.999)

    def test_not_over_another_language(self):
        _, before = self.magic('language=Portuguese\n')
        _, after = self.magic('language=Portuguese\ndescriptions=1\n')
        self.assertGreater(alike(before['spell'], after['spell'])[0], 0.999)


if __name__ == '__main__':
    unittest.main()
