"""What the menu says is in every language, and has room."""
import os
import re
import sys
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path[:0] = [os.path.join(ROOT, 'tools')]
import words

NAME, VALUE = 296, 176  # From where a name begins to its value, and from there to the frame.
JAPANESE = 2
ROW, CLOSE, APART = 500, 8, 24  # The first row of a Band's page: its width, from a name to its value, and between two facts.


def widest(text, language):  # In any of the fonts.
    return words.width_japanese(text) if language == JAPANESE else max(words.width(text), words.width_pixel(text), words.width_classic(text))


def source(name):
    with open(os.path.join(ROOT, 'src', name)) as f:
        return f.read()


class WordsTest(unittest.TestCase):
    def setUp(self):
        self.words = {w[0].replace('\n', ' '): w for w in words.read()}

    def fits(self, text, room):
        for i, word in enumerate(self.words[text]):
            for line in word.split('\n'):
                self.assertLessEqual(widest(line, i), room, line)

    def choices(self):
        found = re.findall(r'(?:SWITCH\("|\{")[a-z]+", "([^"]+)", "([^"]+)"', source('mods/choices.c'))
        self.assertGreater(len(found), 28)
        return found

    def test_choices(self):
        for name, about in self.choices():
            if name != 'Language':
                self.fits(name, NAME), self.fits(about, words.LINE)
        for values in re.findall(r'\*const (?:off_on|how_often|fonts|filters|languages|bars)\[\] = \{(.*)\}', source('mods/choices.c')):
            for value in re.findall('"([^"]+)"', values):
                self.fits(value, VALUE)

    def test_pages(self):
        page = source('menu.c')
        lines = re.findall(r'(?:GO\([A-Z_]+|\{(?:CATALOG|ADJUST|LEAVE|RESET), \w+), "([^"]+)", "([^"]*)"', page)
        self.assertGreater(len(lines), 13)
        for name, about in lines:
            self.fits(name, NAME)
            if about:
                self.fits(about, words.LINE)
        for title in re.findall(r'OF\("([^"]+)"', page):
            self.fits(title, 400)

    def test_all_that_is_said(self):
        # Every text given to said(), and to what gives it on.
        for name in ('menu.c', 'settings_screen.c', 'mods/catalog.c', 'mods/bestiary.c'):
            for call in re.findall(r'(?:said|fact|NUMBER)\(([^;]*);', source(name)):
                for text in re.findall('"([^"]*)"', call):
                    if re.search('[A-Za-z]{2}', text):
                        self.assertIn(text, self.words, name)
        for table in re.findall(r'\b(?:elements|races|names|titles)\[\w*\] = \{([^}]*)\}', source('mods/catalog.c') + source('mods/bestiary.c')):
            for text in re.findall('"([^"]+)"', table):
                self.assertIn(text, self.words)

    def test_the_facts_have_room(self):
        for text in ('Level', 'EXP', 'Attack', 'Magic', 'Speed'):
            self.fits(text, 86)
        for text in ('HP', 'Gil', 'Defense', 'Magic Def.'):
            self.fits(text, 104)
        for text in ('Race', 'Weak to', 'Very weak to', 'Resists', 'Absorbs', 'Immune to', 'Steal', 'Rarer'):
            self.fits(text, 134)

    def test_the_row_of_a_band_has_room(self):
        for i in range(5):
            def wide(*texts):
                return max(widest(self.words[t][i].replace('%d', '99') if t in self.words else t, i) for t in texts)
            facts = [('MP', '%d each'), ('Charge', 'None', '0.188'), ('Target', 'All allies', 'One enemy', 'All enemies', 'Automatic')]
            self.assertLessEqual(sum(wide(name) + CLOSE + wide(*values) for name, *values in facts) + 2 * APART, ROW, i)

    def test_a_long_line_is_broken(self):
        for w in self.words.values():
            for i, text in enumerate(w):
                self.assertLessEqual(text.count('\n'), 1)
                for line in text.split('\n'):
                    self.assertLessEqual(widest(line, i), words.LINE, line)


if __name__ == '__main__':
    unittest.main()
