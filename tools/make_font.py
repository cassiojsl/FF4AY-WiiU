"""Makes the letters in src/os/font: python tools/make_font.py (needs Pillow).

pixel.bin: the pixel letters, in the form of the Wii's own.
classic.bin: others, with what they lack made of theirs or taken from the first.
sharp.bin: those of western.bin, the smooth ones, again and twice as large, from the font they were made of. Four bits a dot."""
import os
import struct

HERE = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'src', 'os', 'font')
FIRST, LAST, CELL, COLUMNS, SHEET = 32, 255, 24, 21, 512
INSTEAD = {'\x7f': ' ', '\xa0': ' ', '\u02c6': '^', '\u2030': '%', '\u2013': '-', '\u02dc': '~', '\u2021': '\u2020'}  # The font lacks these.
CLASSIC, BASE = 8, 10  # At 8 a dot of these is a pixel. Their foot is ten dots down the cell, as that of the others.
MARKS = {'\u0301': ('.##', '##.'), '\u0300': ('##.', '.##'), '\u0302': ('.#.', '#.#'), '\u0303': ('.#.#', '#.#.'), '\u0308': ('##.##',), '\u030a': ('.#.', '#.#', '.#.'), '\u0327': ('.#', '##')}
OURS = {'g': ('.#####', '##.##.', '##.##.', '.####.', '...##.', '####..')}  # The font's own is easily read as an 8. The last row is under the line.
SIZE, UP = 32, 2  # At 32 a dot of the letters is two pixels. They sit two higher than the font has them, for the tails of g and y.


def pack(data):
    """Yay0: runs already seen are given by their distance."""
    flags, links, literals, seen, at = [], bytearray(), bytearray(), {}, 0

    def learn(i):
        seen.setdefault(data[i:i + 3], []).append(i)
    while at < len(data):
        best = far = 0
        for start in reversed(seen.get(data[at:at + 3], [])[-64:]):
            if at - start > 0x1000:
                break
            n = 3
            while n < 0x111 and at + n < len(data) and data[start + n] == data[at + n]:
                n += 1
            if n > best:
                best, far = n, at - start
        if best < 3:
            flags.append(1)
            literals.append(data[at])
            best = 1
        else:
            flags.append(0)
            links += struct.pack('>H', far - 1 | (best - 2 << 12 if best < 0x12 else 0))
            if best >= 0x12:
                literals.append(best - 0x12)
        for i in range(at, at + best):
            learn(i)
        at += best
    flags += [0] * (-len(flags) % 32)
    masks = b''.join(struct.pack('>I', int(''.join(map(str, flags[i:i + 32])), 2)) for i in range(0, len(flags), 32))
    packed = b'Yay0' + struct.pack('>3I', len(data), 16 + len(masks), 16 + len(masks) + len(links)) + masks + links + literals
    return packed + bytes(-len(packed) % 4)


def dots_of(letters, letter):
    from PIL import Image, ImageDraw
    cell = Image.new('1', (CELL // 2, CELL // 2))
    pen = ImageDraw.Draw(cell)
    pen.fontmode = '1'
    pen.text((0, BASE - letters.getmetrics()[0]), letter, font=letters, fill=1)
    return {(x, y) for x in range(CELL // 2) for y in range(CELL // 2) if cell.getpixel((x, y))}


def classic(ttf, other):
    """The same form as font(), whose letters are in other."""
    import unicodedata
    from PIL import Image, ImageFont
    letters, sheet, lengths = ImageFont.truetype(ttf, CLASSIC), Image.new('1', (SHEET, SHEET)), []
    lacks = bytes(letters.getmask('\uffff'))

    def has(letter):
        return letter == ' ' or letter.isascii() and letters.getmask(letter).size[0] and bytes(letters.getmask(letter)) != lacks
    others = unpack_sheet(other)
    from test_font import unpack
    other_widths = unpack(other)[48:272]
    for code in range(FIRST, LAST + 1):
        letter = bytes([code]).decode('cp1252', 'replace')
        base, mark = (unicodedata.normalize('NFD', letter) + '  ')[:2]
        left, top = (code - FIRST) % COLUMNS * CELL, (code - FIRST) // COLUMNS * CELL
        if has(letter) or has(base) and mark in MARKS:
            dots, length = dots_of(letters, base), round(letters.getlength(base))
            if base in OURS:
                rows = OURS[base]
                dots = {(x, BASE + 1 - len(rows) + y) for y, row in enumerate(rows) for x, dot in enumerate(row) if dot == '#'}
                length = len(rows[0]) + 1
            if mark in MARKS:
                if base == 'i':
                    dots = {(x, y) for x, y in dots if y > min(d for _, d in dots)}
                rows, right = MARKS[mark], max(x for x, _ in dots) + 1
                x0 = max(0, (right - len(rows[0])) // 2)
                y0 = BASE if mark == '\u0327' else max(0, min(y for _, y in dots) - 1 - len(rows))
                dots |= {(x0 + x, y0 + y) for y, row in enumerate(rows) for x, dot in enumerate(row) if dot == '#'}
                length = max(length, max(x for x, _ in dots) + 2)
            for x, y in dots:
                sheet.paste(1, (left + 2 * x, top + 2 * y, left + 2 * x + 2, top + 2 * y + 2))
            lengths.append(2 * length)
        else:
            sheet.paste(others.crop((left, top, left + CELL, top + CELL)).point(lambda v: v and 255).convert('1'), (left, top))
            lengths.append(other_widths[code - FIRST])
    return as_the_wiis(sheet, lengths)


def font(ttf):
    from PIL import Image, ImageDraw, ImageFont
    letters, sheet, widths = ImageFont.truetype(ttf, SIZE), Image.new('1', (SHEET, SHEET)), []
    for code in range(FIRST, LAST + 1):
        letter = bytes([code]).decode('cp1252', 'replace')
        if letter == '\ufffd':
            widths.append(0)
            continue
        letter = INSTEAD.get(letter, letter)
        assert letter == ' ' or bytes(letters.getmask(letter)) != bytes(letters.getmask('\uffff')), 'no %r' % letter
        left, top, right, bottom = letters.getbbox(letter)
        y = min(max(-UP, -top), CELL - bottom)  # Accents over capitals push the letter down.
        assert top + y >= 0 and right - min(left, 0) <= CELL, letter
        cell = Image.new('1', (CELL, CELL))
        ImageDraw.Draw(cell).text((-min(left, 0), y), letter, font=letters, fill=1)
        sheet.paste(cell, ((code - FIRST) % COLUMNS * CELL, (code - FIRST) // COLUMNS * CELL))
        widths.append(round(letters.getlength(letter)))
    return as_the_wiis(sheet, widths)


def as_the_wiis(sheet, widths):
    for y in range(0, SHEET, CELL):  # The first row of each, as in the Wii's: smoothed, it would be seen under the letter above it.
        sheet.paste(0, (0, y, SHEET, y + 1))
    dots, image = sheet.load(), bytearray()
    for ty in range(0, SHEET, 8):  # Tiles of 8x8, two bits a dot.
        for tx in range(0, SHEET, 8):
            for y in range(ty, ty + 8):
                row = sum((3 if dots[tx + x, y] else 0) << 14 - 2 * x for x in range(8))
                image += struct.pack('>H', row)
    header = struct.pack('>10HI6H2I4B', 0, FIRST, LAST, FIRST, CELL, 0, CELL, 28, CELL, CELL, SHEET * SHEET // 2, 0, COLUMNS, COLUMNS,
                         SHEET, SHEET, 48, 272, SHEET * SHEET // 2, 0, 85, 170, 255)
    return header + bytes(widths) + image


def unpack_sheet(packed):
    """The letters of a file like the Wii's, as a picture in grays."""
    from PIL import Image
    from test_font import unpack
    data, sheet = unpack(packed), Image.new('L', (SHEET, SHEET))
    dots, at = sheet.load(), 272
    for ty in range(0, SHEET, 8):
        for tx in range(0, SHEET, 8):
            for y in range(ty, ty + 8):
                row = data[at] << 8 | data[at + 1]
                at += 2
                for x in range(8):
                    dots[tx + x, y] = (row >> 14 - 2 * x & 3) * 85
    return sheet


def sharp(ttf, small):
    """Each letter goes where it best covers the small one."""
    from PIL import Image, ImageDraw, ImageFont
    many, room = 8, 4  # Drawn at eight dots for one of the small ones, with four of those around it.
    letters, sheet = ImageFont.truetype(ttf, 20 * many), Image.new('L', (SHEET * 2, SHEET * 2))
    for code in range(FIRST, LAST + 1):
        left, top = (code - FIRST) % COLUMNS * CELL, (code - FIRST) // COLUMNS * CELL
        was = small.crop((left, top, left + CELL, top + CELL))
        if not was.getbbox():
            continue
        letter = bytes([code]).decode('cp1252', 'replace')
        large = Image.new('L', ((CELL + 2 * room) * many,) * 2)
        ImageDraw.Draw(large).text((room * many, room * many), letter, font=letters, fill=255)

        def cell(x, y, size):
            return large.crop((x, y, x + CELL * many, y + CELL * many)).resize((size, size), Image.BOX)

        def apart(place):
            return sum(abs(a - b) for a, b in zip(cell(*place, CELL).tobytes(), was.tobytes()))
        places = [(x, y) for x in range(0, 2 * room * many, 2) for y in range(room * many - 12, room * many + 13, 2)]
        sheet.paste(cell(*min(places, key=apart), CELL * 2), (left * 2, top * 2))
    grays = sheet.tobytes()
    return bytes((grays[i] + 8) // 17 << 4 | (grays[i + 1] + 8) // 17 for i in range(0, len(grays), 2))


if __name__ == '__main__':
    import sys
    sys.path.insert(0, os.path.join(os.path.dirname(HERE), '..', '..', 'tests'))
    with open(os.path.join(HERE, 'western.bin'), 'rb') as f:
        packed = pack(sharp(os.path.join(HERE, 'DroidSans.ttf'), unpack_sheet(f.read())))
    with open(os.path.join(HERE, 'sharp.bin'), 'wb') as out:
        out.write(packed)
    print(len(packed), 'bytes')
    packed = pack(font(os.path.join(HERE, 'pixel.ttf')))
    with open(os.path.join(HERE, 'pixel.bin'), 'wb') as out:
        out.write(packed)
    print(len(packed), 'bytes')
    packed = pack(classic(os.path.join(HERE, 'classic.ttf'), packed))
    with open(os.path.join(HERE, 'classic.bin'), 'wb') as out:
        out.write(packed)
    print(len(packed), 'bytes')
