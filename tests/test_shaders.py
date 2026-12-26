"""How much work the filters give the picture chip. Without Cemu, which says nothing of the console's speed."""
import os
import re
import struct
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SCREEN, DOTS, GAMEPAD = 1280 * 720, 432 * 240, 854 * 480
PIXEL_PROGRAM = 7


def programs():
    """The bytes of each pixel program."""
    with open(os.path.join(ROOT, 'src', 'gx', 'shaders', 'filter.h')) as f:
        text = f.read()
    sizes = {}
    for name, body in re.findall(r'(\w+)_gsh\[\] = \{(.*?)\};', text, re.S):
        data, at = bytes(int(b, 16) for b in re.findall(r'0x(\w\w)', body)), 32
        while at < len(data):
            _, head, _, _, kind, size = struct.unpack_from('>6I', data, at)
            if kind == PIXEL_PROGRAM:
                sizes[name] = size
            at += head + size
    return sizes


class ShadersTest(unittest.TestCase):
    def test_work(self):
        """A program of 14.5 KB for every pixel of the screen took 18 ms on the console, and a frame has 16.7. The rest of a frame takes some 5: a third of that has room."""
        size = programs()
        most = 14552 * SCREEN / 3
        for name, first in (('soft', None), ('lines', None), ('crt', 'glow')):
            work = size[name] * SCREEN + (size[first] * DOTS if first in size else 0) + (size['pad'] * GAMEPAD if name != 'soft' else 0)
            self.assertLess(work, most, '%s: %s' % (name, size))


if __name__ == '__main__':
    unittest.main()
