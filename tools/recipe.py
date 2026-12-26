"""The game taken out of the package, and what puts it back.

The game is linked as ever. Then every bit of it that comes from main.dol is made zero, and what is left is ours: the places of things on the
Wii U, and the instructions of config/patches.txt and config/fifo.txt. The recipe says, for each word, where in main.dol the rest is. The
console does the same as apply() here, in src/load/fill.c, with the main.dol of the player's own WAD.

The recipe, all big-endian:
    4   'FF4R'
    4   how many pieces, each of:  4  part (index in PARTS) << 28 | offset in it,  4  offset in main.dol,  4  bytes
    4   how many bytes of marks follow. A mark is about one word, counted through the pieces in order; words without one come whole.
        1   words since the last mark << 3 | kind of word (index in MASKS). 31 words: the number follows in 2 bytes. Kind SKIP is no word.
"""
import os
import re
import struct

from elf import SHT_SYMTAB, Elf

PARTS = '.game_text', '.game_rodata', '.sdata2', '.game_data', '.sdata'
# Of a word, the bits that come from main.dol.
MASKS = 0x00000000, 0xFFFF0000, 0x0000FFFF, 0xFC000003, 0xFFFF0003, 0xFFE00000
SKIP = 7
SPACE = 0x20000  # As in src/load/recipe.S.
ADDR32, HALVES, REL24, REL14, SDA21 = 1, (4, 5, 6), 10, 11, 109


def origins(layout, folder):
    """[(section, offset, address, bytes)] of the object that ld made with the map `layout`, from the assembly of dtk in `folder`."""
    found, places = [], {}
    with open(layout, encoding='utf-8') as f:
        text = f.read()
    text = text[text.index('Linker script and memory map'):]
    for section, offset, size, path in re.findall(r'^ (\S+)\s+0x([0-9a-f]+)\s+0x([0-9a-f]+) (.+\.o)$', text, re.M):
        name = os.path.splitext(os.path.basename(path))[0]
        if name not in places:
            with open(os.path.join(folder, name + '.s'), encoding='utf-8') as f:
                pieces = re.findall(r'^# 0x([0-9A-F]+)\.\.0x([0-9A-F]+) \| size: .*\n(.+)$', f.read(), re.M)
            places[name] = {re.sub(r'^\.section |,.*', '', of).strip(): (int(start, 16), int(end, 16)) for start, end, of in pieces}
        if int(size, 16):
            start, end = places[name][section]
            found.append((section, int(offset, 16), start, min(int(size, 16), end - start)))
    return found


def _in_file(dol, address):
    for i in range(18):
        offset, start, size = (struct.unpack_from('>I', dol, table + i * 4)[0] for table in (0, 0x48, 0x90))
        if size and start <= address < start + size:
            return offset + address - start
    return None  # Memory that starts as zero.


def make(whole, dol, layout, places):
    """(recipe, {address: the bits of its word that are the game's}, [address in main.dol of each word that is ours]).
    `layout` is the map of the linked file, `places` what origins() found."""
    at = {}  # Of each section of game.o, in the linked file.
    with open(layout, encoding='utf-8') as f:
        for section, address in re.findall(r'^ (\S+)\s+0x([0-9a-f]+)\s+0x[0-9a-f]+ .*[\\/]game[\\/]game\.o$', f.read(), re.M):
            at[section] = int(address, 16)
    parts = [next(s for s in whole.sections if s.name == name) for name in PARTS]
    pieces = []
    for section, offset, address, size in places:
        source = _in_file(dol, address)
        if source is None:
            continue
        address = at[section] + offset
        part = next(i for i, p in enumerate(parts) if p.address <= address and address + size <= p.address + p.size)
        place = address - parts[part].address
        if place % 4 or source % 4:
            raise ValueError('%s+%x is not at a whole word' % (PARTS[part], place))
        pieces.append((part, place, source, size))
    pieces.sort()
    joined = []
    for part, place, source, size in pieces:
        if joined and joined[-1][0] == part and joined[-1][1] + joined[-1][3] == place and joined[-1][2] + joined[-1][3] == source:
            joined[-1][3] += size
        else:
            joined.append([part, place, source, size])
    kinds = {}
    for i, part in enumerate(parts):
        for r in whole.relocations(part):
            kind = 0 if r.type == ADDR32 else (2 if r.offset % 4 == 0 else 1) if r.type in HALVES else {REL24: 3, REL14: 4, SDA21: 5}[r.type]
            word = i, (r.offset - part.address) & ~3
            if word in kinds:
                raise ValueError('two places in one word: %s+%x' % (PARTS[i], word[1]))
            kinds[word] = kind
    marks, since, masks, ours = bytearray(), [0], {}, []

    def mark(kind):
        while since[0] > 0xFFFF:
            marks.extend(struct.pack('>BH', 31 << 3 | SKIP, 0xFFFF))
            since[0] -= 0xFFFF
        marks.extend(struct.pack('>B', since[0] << 3 | kind) if since[0] < 31 else struct.pack('>BH', 31 << 3 | kind, since[0]))
        since[0] = 0
    for part, place, source, size in joined:
        data = whole.bytes(parts[part])
        for i in range(0, size, 4):
            kind = kinds.get((part, place + i))
            mask = 0xFFFFFFFF if kind is None else MASKS[kind]
            if size - i < 4:
                mask &= -1 << 8 * (4 - size + i) & 0xFFFFFFFF
            here, there = (int.from_bytes(d[o:o + 4].ljust(4, b'\0'), 'big') for d, o in ((data, place + i), (dol, source + i)))
            if (here ^ there) & mask:
                kind, mask = 0, 0
                ours.append(source + i)
            masks[parts[part].address + place + i] = mask
            if kind is not None:
                mark(kind)
            else:
                since[0] += 1
    out = b'FF4R' + struct.pack('>I', len(joined))
    out += b''.join(struct.pack('>3I', part << 28 | place, source, size) for part, place, source, size in joined)
    out += struct.pack('>I', len(marks)) + marks
    if len(out) > SPACE:
        raise ValueError('the recipe needs %d bytes' % len(out))
    return out, masks, ours


def words(recipe):
    """(part, offset in it, offset in main.dol, bits that come from there) of every word."""
    count, = struct.unpack_from('>I', recipe, 4)
    pieces = [struct.unpack_from('>3I', recipe, 8 + i * 12) for i in range(count)]
    at = 12 + count * 12
    end = at + struct.unpack_from('>I', recipe, at - 4)[0]
    marked, word = {}, -1
    while at < end:
        since, kind = recipe[at] >> 3, recipe[at] & 7
        at += 1
        if since == 31:
            since, at = int.from_bytes(recipe[at:at + 2], 'big'), at + 2
        word += since
        if kind != SKIP:
            word += 1
            marked[word] = MASKS[kind]
    word = 0
    for to, source, size in pieces:
        for i in range(0, size, 4):
            mask = marked.get(word, 0xFFFFFFFF)
            yield PARTS[to >> 28], (to & 0xFFFFFFF) + i, source + i, mask & -1 << 8 * max(4 - size + i, 0) & 0xFFFFFFFF
            word += 1


def apply(memory, recipe, dol):
    """What src/load/fill.c does. `memory`: {part: bytearray}, blank, which it fills in and returns."""
    for part, place, source, mask in words(recipe):
        here = int.from_bytes(memory[part][place:place + 4], 'big')
        there = int.from_bytes(dol[source:source + 4], 'big')
        memory[part][place:place + 4] = (here & ~mask | there & mask).to_bytes(4, 'big')
    return memory


def install(path, linked, dol, layout, places):
    """In the file at `path`, which is `linked` with some relocations less, the game made blank and the recipe put in its place."""
    whole = Elf(linked)
    recipe, masks, ours = make(whole, dol, layout, places)
    with open(path, 'rb') as f:
        data = bytearray(f.read())
    for part in PARTS:
        section = next(s for s in whole.sections if s.name == part)
        for at in range(section.offset, section.offset + section.size, 4):
            mask = masks.get(section.address + at - section.offset)
            if mask:
                word, = struct.unpack_from('>I', data, at)
                struct.pack_into('>I', data, at, word & ~mask)
    for table in whole.sections:  # Nor its names: those are of no use there.
        if table.type == SHT_SYMTAB:
            strings = whole.sections[table.link]
            kept = bytearray(strings.size)  # Together, as one name can be the end of another: printf of g_printf.
            for at in range(table.offset, table.offset + table.size, 16):
                name, = struct.unpack_from('>I', data, at)
                text = data[strings.offset + name:data.index(b'\0', strings.offset + name)]
                if text.startswith(b'g_'):
                    data[at:at + 4] = bytes(4)
                else:
                    kept[name:name + len(text)] = text
            data[strings.offset:strings.offset + strings.size] = kept
    symbol = whole.symbol('recipe')
    section = whole.sections[symbol.section]
    at = section.offset + symbol.value - section.address
    data[at:at + len(recipe)] = recipe
    with open(path, 'wb') as f:
        f.write(data)
    return ours


def plain(piece):
    """Such as anyone's program has: few different bytes, or evenly climbing numbers."""
    steps = {(b - a) & 0xFF for a, b in zip(piece, piece[1:])}
    halves = [int.from_bytes(piece[i:i + 2], 'big') for i in range(0, len(piece) - 1, 2)]
    return len(set(piece)) < 6 or len(steps) < 4 or {b - a for a, b in zip(halves, halves[1:])} == {1}


def shared(package, dol, size=16, also=()):
    """[(section, offset, offset in main.dol)] of the pieces of the package that are in main.dol too, but for those also in `also`."""
    index, result = {}, []
    for section in package.sections:
        data = package.bytes(section) if section.type not in (2, 4) else b''
        for at in range(0, len(data) - size + 1, 4):
            index.setdefault(data[at:at + size], (section.name, at))
    for at in range(len(dol) - size + 1):
        piece = dol[at:at + size]
        if piece in index and not plain(piece) and not any(piece in other for other in also):
            result.append(index[piece] + (at, piece.hex()))
    return result
