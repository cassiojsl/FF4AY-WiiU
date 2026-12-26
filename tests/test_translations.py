"""What the translations have of the story, against the player's own copy of the game (orig/content, by tools/extract.py)."""
import functools
import os
import re
import sys
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path[:0] = [os.path.join(ROOT, 'tools'), os.path.join(ROOT, 'tests')]
import gamefiles

TALES = 'pro ryd yan pal edg pol gil cai gol endA endB endC endD'.split()


def tidy(text):
    return '\n'.join(line.rstrip(' ') for line in text.replace('\r', '').split('\n')).strip(' \n')


def print_of(text):
    """As in src/mods/language.c."""
    value = 14695981039346656037
    for byte in text.encode():
        value = (value ^ byte) * 1099511628211 & (1 << 64) - 1
    return value


@functools.lru_cache(None)
def story(language):
    """{(record or -1, print): text}"""
    with open(os.path.join(ROOT, 'assets', 'content', 'translations', language, 'dialogue.txt'), encoding='utf-8') as f:
        parts = re.split(r'(?m)^(?=\[en)', f.read())[1:]
    found = {}
    for part in parts:
        m = re.match(r'\[en(?: (\d+))? #([0-9a-f]{16})\]\n\[(?:pt|es)\]\n(.*)', part, re.S)
        assert m, part[:60]
        found[int(m[1] or -1), int(m[2], 16)] = tidy(m[3])
    return found


@functools.lru_cache(None)
def english():
    """[(tale, record, text)] of the game."""
    found = []
    for tale in TALES:
        data, at = gamefiles.files(tale)['fld/message.dat'], 0
        for record in range(2000):
            if at + 2 > len(data):
                break
            texts = []
            for _ in range(3):
                size = int.from_bytes(data[at:at + 2], 'big')
                texts.append(data[at + 2:at + 2 + size].decode('utf-16-be', 'replace'))
                at += 2 + size
            if tidy(texts[1]):
                found.append((tale, record, tidy(texts[1])))
    return found


class TranslationsTest(unittest.TestCase):
    def test_none_is_missing_in_portuguese(self):
        # What the Spanish has: it leaves out only the names at the end.
        have, all_of = story('portuguese'), story('spanish')
        missing = {text for _, record, text in english() for p in [print_of(text)]
                   if ((record, p) in all_of or (-1, p) in all_of) and (record, p) not in have and (-1, p) not in have}
        self.assertEqual(len(missing), 0, sorted(missing)[:3])

    def test_same_codes(self):
        codes = lambda text: re.findall(r'%[0-9.+ l-]*\w|<[^>]*>', text)
        for tale, record, text in english():
            said = story('portuguese').get((record, print_of(text)), story('portuguese').get((-1, print_of(text))))
            if said is not None:
                self.assertEqual(codes(said), codes(text), (tale, record))
                self.assertLess(len(said), 0x400)


if __name__ == '__main__':
    unittest.main()
