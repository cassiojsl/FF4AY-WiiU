"""The descriptions of ff4tay-recomp without the game's own, which it keeps beside each: python tools/make_texts.py <its folder mods>

They go to assets/content/texts, in the .wuhb. A record is known by its name, [Twincast #61] being the one of that number."""
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TO = os.path.join(ROOT, 'assets', 'content', 'texts')
MOST_BYTES = 128  # With the zero at the end.
FILES = {'bands': 2, 'commands': 2, 'spells': 2, 'bands_catalog': 6}  # How many lines each may have.
SOURCE = '# From ff4tay-recomp (https://github.com/ff4tay-pixel/ff4tay-recomp, GPL-3.0-or-later).'


def check(name, text):
    """[(record, lines)] of a file, or ValueError."""
    found, seen = [], set()
    for number, line in enumerate(text.splitlines(), 1):
        def wrong(why):
            return ValueError('%s, line %d: %s: %s' % (name, number, why, line))
        if line.startswith('#'):
            if number > 1:
                raise wrong('a comment')
        elif re.fullmatch(r'\[.+\]', line):
            if line in seen:
                raise wrong('it is there twice')
            seen.add(line)
            found.append((line[1:-1], []))
        elif line:
            if not found:
                raise wrong('before any name')
            if re.search('[;_~]', line):
                raise wrong('the game takes ; _ and ~ for something else')
            line.encode('latin-1')
            found[-1][1].append(line)
            if len(found[-1][1]) > FILES[name]:
                raise wrong('too many lines')
            if FILES[name] == 2 and len('\n'.join(found[-1][1])) >= MOST_BYTES:
                raise wrong('too long')
    if any(not lines for _, lines in found):
        raise ValueError(name + ': a name without a text')
    return found


def bare(text):
    lines = [l.rstrip() for l in text.lstrip('\ufeff').splitlines() if l.strip() and not l.startswith('#')]
    return '\n'.join([SOURCE] + [('\n' if l.startswith('[') else '') + l for l in lines]) + '\n'


if __name__ == '__main__':
    os.makedirs(TO, exist_ok=True)
    for name in FILES:
        with open(os.path.join(sys.argv[1], name + '.txt'), encoding='utf-8') as f:
            text = bare(f.read())
        print(name, len(check(name, text)))
        with open(os.path.join(TO, name + '.txt'), 'w', encoding='utf-8', newline='\n') as f:
            f.write(text)
