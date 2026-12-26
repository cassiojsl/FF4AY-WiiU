"""Look in the game's object for what would break once its code is moved to the Wii U: addresses the splitter did not
recognise, the Wii's hardware registers, and instructions a Wii U application may not run.

Usage:  python tools/audit.py          (exit code 1 if anything is not in config/audit_allow.txt)
"""
import bisect
import glob
import os
import re
import struct
import sys
from collections import Counter, namedtuple

from elf import SHF_EXECINSTR, Elf
from split import GAME, ROOT, read_replaced

ALLOW = os.path.join(ROOT, 'config', 'audit_allow.txt')
Finding = namedtuple('Finding', 'kind function offset value')

LOW = range(0x80000000, 0x80004000), range(0xC0000000, 0xC0004000)  # Where the Wii keeps facts about itself.
HARDWARE = range(0xCC000000, 0xCC010000), range(0xCD000000, 0xCD010000), range(0xCD800000, 0xCD810000)
PROGRAM = range(0x80004000, 0x802AAED4)
MEMORIES = PROGRAM, range(0x802AAED4, 0x81800000), range(0x90000000, 0x94000000), range(0xC0004000, 0xC1800000), range(0xD0000000, 0xD4000000)
ADDRESSES = HARDWARE + (range(0xC0004000, 0xC02AAED4),)  # Those that data can hold; others are too common as numbers.
USER_SPR = {1, 8, 9, 268, 269}  # XER, LR, CTR, time base.
PRIVILEGED_X = {83, 146, 210, 242, 470, 595, 659}  # mfmsr mtmsr mtsr mtsrin dcbi mfsr mfsrin
MTSPR, MFSPR = 467, 339


MEMORY = set(range(32, 58)) | {60, 61}  # Loads and stores with a displacement, paired singles included.


def displacement(word):
    return (word & 0xFFF ^ 0x800) - 0x800 if word >> 26 in (56, 57, 60, 61) else signed(word)


def signed(value):
    return (value & 0xFFFF ^ 0x8000) - 0x8000


def kind_of(address, used):
    """`used`: it is read or written there. Otherwise a value under the program is taken for a number, such as a sign bit."""
    if address in PROGRAM or used and any(address in r for r in MEMORIES):
        return 'code-address'
    if any(address in r for r in LOW):
        return 'code-address' if used else 'constant'
    if any(address in r for r in HARDWARE):
        return 'hardware'
    return None


INDEXED = {20, 23, 55, 87, 119, 151, 183, 215, 247, 279, 311, 343, 375, 407, 439, 535, 567, 599, 631, 663, 695, 727, 759, 983}

# op 31: these write rA; these write no general register; the rest write rD.
TO_A = {24, 26, 28, 60, 124, 284, 316, 412, 444, 476, 536, 792, 824, 922, 954}
TO_NONE = {0, 4, 32, 54, 86, 144, 146, 150, 151, 183, 215, 246, 247, 278, 407, 439, 467, 470, 535, 567, 598, 599, 631, 661, 662,
           663, 695, 725, 727, 759, 854, 918, 982, 983, 1014}


def written(word):
    """The general registers an instruction changes, those of a call included."""
    op, d, a, x = word >> 26, word >> 21 & 31, word >> 16 & 31, word >> 1 & 0x3FF
    if op == 18 and word & 1 or op == 19 and x == 528 and word & 1 or op == 19 and x == 16 and word & 1:
        return set(range(3, 13)) | {0}
    if op in (7, 8, 12, 13, 14, 15, 32, 34, 40, 42):
        return {d}
    if op in (33, 35, 41, 43):
        return {d, a}
    if op in (37, 39, 45, 49, 51, 53, 55, 57, 61) or 20 <= op <= 29 and op != 22:
        return {a}
    if op == 46:
        return set(range(d, 32))
    if op == 31 and x not in TO_NONE:
        return {a} if x in TO_A else {d}
    return set()


def is_privileged(word):
    op, x = word >> 26, word >> 1 & 0x3FF
    if op == 31 and x in (MTSPR, MFSPR):
        return (word >> 16 & 31 | word >> 6 & 0x3E0) not in USER_SPR
    return op == 17 or op == 31 and x in PRIVILEGED_X or op == 19 and x == 50 or op == 4 and x == 1014


def scan_function(name, start, words, relocated):
    """Follows each `lis` to the instructions that add the low half to it."""
    found, high, arguments = [], {}, {}  # register: [offset of its lis, value, whether something used it]

    def add(kind, offset, value):
        if kind:
            found.append(Finding(kind, name, offset, value))

    def drop(register):
        entry = high.pop(register, None)
        if entry and not entry[2]:
            add(kind_of(entry[1], False), entry[0], entry[1])
    for i, word in enumerate(words):
        offset, op, d, a = start + 4 * i, word >> 26, word >> 21 & 31, word >> 16 & 31
        if is_privileged(word):
            add('privileged', offset, word)
        value = None
        if offset not in relocated:
            if (op == 14 or op in MEMORY) and a in (2, 13):
                add('small-data', offset, word)
            if (op == 14 or op in MEMORY) and a in high:
                value = high[a][1] + displacement(word) & 0xFFFFFFFF
                source = a
            elif op == 24 and d in high:  # ori
                value = high[d][1] | word & 0xFFFF
                source = d
        if value is not None and kind_of(value, op >= 32):
            add(kind_of(value, op >= 32), offset, value)
            high[source][2] = True
        if op == 31 and word >> 1 & 0x3FF in INDEXED:
            for register in {a, word >> 11 & 31}:
                if register in high and kind_of(high[register][1], True):
                    add(kind_of(high[register][1], True), offset, high[register][1])
                    high[register][2] = True
        elif op in (15, 25) and word & 0xFFFF == 0x8000 and a and offset not in relocated and not compared(words, i, d):
            add('conversion', offset, word)
        copied = high[d][1] if op == 31 and word >> 1 & 0x3FF == 444 and d == word >> 11 & 31 and d in high else None
        if op == 18 and word & 1:  # A call: what it is given may be an address of the Wii's own facts.
            for register in range(3, 11):
                low = arguments.get(register, 0)
                if any(low in r for r in LOW) and low & 0x3FFF >= 0x20:
                    add('argument', offset, low)
        changed = written(word)
        for register in changed:
            drop(register)
            arguments.pop(register, None)
        if op == 14 and value is not None:
            arguments[d] = value
        if copied is not None:
            high[a] = [offset, copied, True]  # Told of already, by its lis.
        if op == 15 and a == 0 and offset not in relocated:
            high[d] = [offset, (word & 0xFFFF) << 16, False]
    for register in list(high):
        drop(register)
    return found


def compared(words, i, register):
    """Whether the sum at `i` is only compared with 0, at once or, in r0, which can't be a base, after another instruction."""
    return 10 << 26 | register << 16 in words[i + 1:i + (2 if register else 3)]


def scan(path, replaced):
    elf, found = Elf(path), []
    for section in elf.sections:
        if section.type != 1 or not section.flags & 2 or not section.size:
            continue
        relocated = {r.offset & ~3 for r in elf.relocations(section)}
        words = [w for w, in struct.iter_unpack('>I', elf.bytes(section)[:section.size & ~3])]
        names = sorted((s.value, s.size, s.name[2:]) for s in elf.symbols if s.section == section.index and s.size and s.type in (1, 2))
        if section.flags & SHF_EXECINSTR:
            for start, size, name in names:
                if name not in replaced:
                    found += scan_function(name, start, words[start // 4:(start + size) // 4], relocated)
            continue
        starts = [n[0] for n in names]
        for i, word in enumerate(words):
            if 4 * i not in relocated and (word in PROGRAM or word in LOW[0] and word & 0x3FFF or any(word in r for r in ADDRESSES)):
                at = bisect.bisect_right(starts, 4 * i) - 1
                start, name = (names[at][0], names[at][2]) if at >= 0 else (0, section.name)
                found.append(Finding('data-address', name, 4 * i - start, word))
    return found


def reachable(path, replaced, roots):
    """{function or data: what led to it} for everything the roots use, directly or not, without going into replaced functions."""
    elf, uses = Elf(path), {}
    named = {}  # section: ([starts], [names])
    for s in sorted(elf.symbols, key=lambda s: s.value):
        if s.section and s.name and s.type in (1, 2):
            starts, names = named.setdefault(s.section, ([], []))
            starts.append(s.value)
            names.append(s.name[2:])

    def owner(section, offset):
        starts, names = named.get(section, ((), ()))
        at = bisect.bisect_right(starts, offset) - 1
        return names[at] if at >= 0 else None
    for section in elf.sections:
        if section.name in ('extab', 'extabindex'):
            continue
        for r in elf.relocations(section):
            target = owner(r.symbol.section, r.symbol.value + r.addend) if r.symbol.section else None
            uses.setdefault(owner(section.index, r.offset), set()).add(target)
    found, todo = {r: None for r in roots}, list(roots)
    while todo:
        name = todo.pop()
        for target in sorted(uses.get(name, set()) - {None}):
            if target not in found and target not in replaced:
                found[target] = name
                todo.append(target)
    return found


def called_by_ours(names):
    """The functions of the game that src/ names."""
    found = set()
    for path in glob.glob(os.path.join(ROOT, 'src', '**', '*.c'), recursive=True):
        with open(path, encoding='utf-8') as f:
            found |= set(re.findall(r'\bg_(\w+)', f.read()))
    return found & names


def read_allowed(path=ALLOW):
    """Lines of `kind function [value]  # reason`."""
    allowed = set()
    with open(path, encoding='utf-8') as f:
        for line in f:
            row = line.split('#')[0].split()
            if row:
                allowed.add(tuple(row))
    return allowed


def main():
    allowed, replaced = read_allowed(), read_replaced()
    elf = Elf(GAME)
    constructors = [r.symbol.name[2:] for s in elf.sections if s.name == '.ctors' for r in elf.relocations(s)]
    functions = {s.name[2:] for s in elf.symbols if s.section and s.type == 2} - replaced
    used = reachable(GAME, replaced, ['main'] + constructors + sorted(called_by_ours(functions)))
    left = [f for f in scan(GAME, replaced)
            if f.kind != 'constant' and (f.function in used or f.function.startswith('@etb_')) and not {(f.kind, f.function), (f.kind, f.function, '%08X' % f.value)} & allowed]
    for f in left:
        print('%-13s %-40s +%05X %08X  from %s' % (f + (used.get(f.function),)))
    print('%d left: %s' % (len(left), dict(Counter(f.kind for f in left))))
    return bool(left)


if __name__ == '__main__':
    sys.exit(main())
