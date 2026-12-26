"""What the menu Options says in each language, from config/words.txt: a table in C, in the letters the game takes."""
import os
import re
import struct

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
WORDS = os.path.join(ROOT, 'config', 'words.txt')
CODE = os.path.join(ROOT, 'build', 'words.c')
ENCODINGS = ['latin-1', 'latin-1', 'cp932', 'latin-1', 'latin-1']  # English, French, Japanese, Spanish, Portuguese.
LINE = 500    # The widest a line under the page may be.
KANA = 25     # A Japanese letter.
PERCENT = {'western.bin': 90, 'pixel.bin': 74, 'classic.bin': 72}  # Of the letters, as the game draws them (src/os/font.c).


def unpack(d):
    """Nintendo's Yay0."""
    size, links, literals = struct.unpack('>3I', d[4:16])
    out, flags, left = bytearray(), 16, 0
    while len(out) < size:
        if not left:
            mask, left = struct.unpack('>I', d[flags:flags + 4])[0], 32
            flags += 4
        left -= 1
        if mask >> left & 1:
            out.append(d[literals])
            literals += 1
            continue
        link = struct.unpack('>H', d[links:links + 2])[0]
        links += 2
        n = link >> 12
        if n:
            n += 2
        else:
            n = d[literals] + 0x12
            literals += 1
        for _ in range(n):
            out.append(out[-(link & 0xfff) - 1])
    return bytes(out)


def widths(name):
    with open(os.path.join(ROOT, 'src', 'os', 'font', name), 'rb') as f:
        font = unpack(f.read())
    at = int.from_bytes(font[0x22:0x24], 'big')
    return [w * PERCENT[name] // 100 - 1 for w in font[at:at + 224]]


def width(text, table=widths('western.bin')):
    return sum(8 if c == 32 else 12 if 48 <= c < 58 else table[c - 32] for c in text.encode('latin-1'))


def width_pixel(text, table=widths('pixel.bin')):
    return width(text, table)


def width_classic(text, table=widths('classic.bin')):
    return width(text, table)


def width_japanese(text):
    return sum(KANA if ord(c) > 0xff else 14 for c in text)


def codes(text):
    return re.findall(r'%[0-9.]*[a-z%]', text)


def broken(text, width=width, after=' '):
    """In two lines, as even as can be, if one is not enough."""
    if width(text) <= LINE:
        return text
    at = min((i for i, c in enumerate(text) if c in after and i + 1 < len(text)), key=lambda i: max(width(text[:i + 1]), width(text[i + 1:])))
    return text[:at + 1].rstrip(' ') + '\n' + text[at + 1:]


def read(path=WORDS):
    """[(English, French, Japanese, Spanish, Portuguese)], or ValueError."""
    found = []
    with open(path, encoding='utf-8') as f:
        for number, line in enumerate(f, 1):
            if line.startswith('#') or not line.strip():
                continue
            words = [w.strip() for w in line.split('|')]
            if len(words) != 5 or not all(words):
                raise ValueError('line %d: not in five languages: %s' % (number, line))
            if any(codes(w) != codes(words[0]) for w in words):
                raise ValueError('line %d: the numbers are not the same: %s' % (number, line))
            if any(re.search('[;_~]', w) for w in words):
                raise ValueError('line %d: the game takes ; _ and ~ for something else' % number)
            for word, encoding in zip(words, ENCODINGS):
                word.encode(encoding)
            if any(words[0] == other[0] for other in found):
                raise ValueError('line %d: it is there twice: %s' % (number, words[0]))
            found.append(tuple(broken(w, width_japanese, '、。　：で') if e == 'cp932' else broken(w) for w, e in zip(words, ENCODINGS)))
    return found


def generate():
    def c(text, encoding):
        return '"%s"' % ''.join('\\%03o' % b for b in text.encode(encoding))
    rows = ['  {%s},' % ', '.join(c(w, e) for w, e in zip(words, ENCODINGS)) for words in read()]
    with open(CODE, 'w', newline='\n') as f:
        f.write('// From config/words.txt, by tools/words.py.\nconst char *const words[][5] = {\n%s\n};\nconst int word_count = %d;\n' % ('\n'.join(rows), len(rows)))
