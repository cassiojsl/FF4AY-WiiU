"""Files of the game out of the player's own copy, for the tests that need to know what is in them."""
import functools
import glob
import os
import struct

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CONTENT = os.path.join(ROOT, 'orig', 'content')  # By tools/extract.py.


def lz(data, at=0):
    """Nintendo's LZ10 and LZ11."""
    kind, size, at = data[at], int.from_bytes(data[at + 1:at + 4], 'little'), at + 4
    if not size:
        size, at = int.from_bytes(data[at:at + 4], 'little'), at + 4
    out = bytearray()
    while len(out) < size:
        flags, at = data[at], at + 1
        for bit in range(7, -1, -1):
            if len(out) >= size:
                break
            if not flags >> bit & 1:
                out.append(data[at])
                at += 1
                continue
            a, b = data[at], data[at + 1]
            if kind == 0x10:
                count, back, at = (a >> 4) + 3, ((a & 15) << 8 | b) + 1, at + 2
            elif a >> 4 == 0:
                c = data[at + 2]
                count, back, at = ((a & 15) << 4 | b >> 4) + 0x11, ((b & 15) << 8 | c) + 1, at + 3
            elif a >> 4 == 1:
                c, d = data[at + 2], data[at + 3]
                count, back, at = ((a & 15) << 12 | b << 4 | c >> 4) + 0x111, ((c & 15) << 8 | d) + 1, at + 4
            else:
                count, back, at = (a >> 4) + 1, ((a & 15) << 8 | b) + 1, at + 2
            for _ in range(count):
                out.append(out[-back])
    return bytes(out[:size])


@functools.lru_cache(None)
def tale(name):
    """The archive of a tale: pro, ryd, yan, pal, edg, pol, gil, cai, gol, endA to endD."""
    for path in glob.glob(os.path.join(CONTENT, '*', '*.app')):
        with open(path, 'rb') as f:
            data = f.read()
        if data[:4] != b'\x55\xaa\x38\x2d':
            continue
        root = struct.unpack('>I', data[4:8])[0]
        count = struct.unpack('>I', data[root + 8:root + 12])[0]
        for i in range(1, count):
            at_name, at, size = struct.unpack('>III', data[root + 12 * i:root + 12 * i + 12])
            if not at_name >> 24 and data[root + 12 * count + at_name:].split(b'\0', 1)[0] == b'data_%s.bin' % name.encode():
                return data[at:at + size]
    raise FileNotFoundError(name)


@functools.lru_cache(None)
def files(name):
    """{name: bytes} of all in it."""
    data, found, blocks = tale(name), {}, {}
    index = lz(data, struct.unpack('>I', data[12:16])[0])
    for k in range(int.from_bytes(index[:4], 'little')):
        at_name, length, block, _, at, size = struct.unpack('<6I', index[4 + 24 * k:28 + 24 * k])
        if block not in blocks:
            blocks[block] = lz(data, block)
        found[index[at_name:at_name + length].decode('latin1')] = blocks[block][at:at + size]
    return found


def maps(name):
    """{number: bytes} of its maps."""
    index, pack, found = files(name)['fmp/mpidx.dat'], files(name)['fmp/mpk.dat'], {}
    count = struct.unpack('<H', index[:2])[0]
    at = struct.unpack('>%dI' % count, pack[4:4 + 4 * count]) + (len(pack),)
    for i, number in enumerate(struct.unpack('<%dH' % count, index[2:2 + 2 * count])):
        one = pack[at[i]:at[i + 1]]
        if one:
            found[number] = lz(one) if one[0] in (0x10, 0x11) else one
    return found
