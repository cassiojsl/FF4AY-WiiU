"""Just enough of ELF32 big-endian to look inside the game's objects."""
import struct
import zlib
from collections import namedtuple

Section = namedtuple('Section', 'name type flags address offset size link info entry index')
Symbol = namedtuple('Symbol', 'name value size type binding section')
Relocation = namedtuple('Relocation', 'offset type symbol addend')

SHT_SYMTAB, SHT_RELA, SHT_NOBITS = 2, 4, 8
SHF_EXECINSTR = 4
SHF_DEFLATED = 0x08000000  # Of a finished program of the Wii U.
BINDING = {0: 'local', 1: 'global', 2: 'weak'}


class Elf:
    def __init__(self, path):
        with open(path, 'rb') as f:
            self.data = f.read()
        if self.data[:6] != b'\x7fELF\1\2':
            raise ValueError('%s is not a big-endian ELF32' % path)
        at, = struct.unpack_from('>I', self.data, 0x20)
        size, count, names = struct.unpack_from('>3H', self.data, 0x2E)
        raw = [struct.unpack_from('>10I', self.data, at + i * size) for i in range(count)]
        texts = self.bytes(Section('', *raw[names][1:8], raw[names][9], names))
        self.sections = [Section(self._text(texts, r[0]), *r[1:8], r[9], i) for i, r in enumerate(raw)]
        self.symbols = []
        for table in self.sections:
            if table.type == SHT_SYMTAB:
                strings = self.bytes(self.sections[table.link])
                for name, value, size, info, _, section in struct.iter_unpack('>IIIBBH', self.bytes(table)):
                    self.symbols.append(Symbol(self._text(strings, name), value, size, info & 15, BINDING.get(info >> 4), section))
        self.by_name = {s.name: s for s in self.symbols if s.name and s.section}

    @staticmethod
    def _text(data, at):
        return data[at:data.index(b'\0', at)].decode('latin-1')

    def bytes(self, section):
        data = b'' if section.type == SHT_NOBITS else self.data[section.offset:section.offset + section.size]
        return zlib.decompress(data[4:]) if data and section.flags & SHF_DEFLATED else data

    def at(self, address, size):
        """Of a linked file."""
        for s in self.sections:
            data = self.bytes(s) if s.address <= address else b''
            if s.address and address + size <= s.address + len(data):
                return data[address - s.address:address - s.address + size]
        raise ValueError('nothing at %08X' % address)

    def symbol(self, name):
        return self.by_name[name]

    def relocations(self, section):
        """Of the given section, in the order of the file."""
        for table in self.sections:
            if table.type == SHT_RELA and table.info == section.index:
                for offset, info, addend in struct.iter_unpack('>IIi', self.bytes(table)):
                    yield Relocation(offset, info & 0xFF, self.symbols[info >> 8], addend)

    def word(self, address):
        """Of a linked file."""
        for s in self.sections:
            if s.address and s.type != SHT_NOBITS and s.address <= address < s.address + s.size:
                return struct.unpack_from('>I', self.data, s.offset + address - s.address)[0]
        raise ValueError('nothing at %08X' % address)

    def branch_target(self, address):
        word = self.word(address)
        if word >> 26 != 18:
            raise ValueError('no branch at %08X' % address)
        distance = (word & 0x03FFFFFC ^ 0x02000000) - 0x02000000
        return distance if word & 2 else address + distance

    def without_relocations(self, kind):
        """The file with every relocation of this kind turned into none."""
        data = bytearray(self.data)
        for table in self.sections:
            if table.type == SHT_RELA:
                for at in range(table.offset, table.offset + table.size, 12):
                    if data[at + 7] == kind:
                        data[at + 4:at + 8] = bytes(4)
        return bytes(data)
