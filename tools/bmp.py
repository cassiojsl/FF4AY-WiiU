"""Reads the pictures the port writes: BMP of 24 bits, bottom row first."""
import struct


class Picture:
    def __init__(self, path):
        with open(path, 'rb') as f:
            data = f.read()
        self.width, self.height = struct.unpack_from('<ii', data, 18)
        self.row, self.data = (self.width * 3 + 3) // 4 * 4, data[54:]
        if data[:2] != b'BM' or len(self.data) != self.row * self.height:
            raise ValueError('not a whole picture: ' + path)

    def at(self, x, y):
        """(red, green, blue), from the top left."""
        start = (self.height - 1 - y) * self.row + x * 3
        b, g, r = self.data[start:start + 3]
        return r, g, b

    def colors(self, step=4):
        return {self.at(x, y) for y in range(0, self.height, step) for x in range(0, self.width, step)}

    def differs(self, other, area=None):
        """How many pixels do, in all of it or from (left, top) to before (right, bottom)."""
        left, top, right, bottom = area or (0, 0, self.width, self.height)
        return sum(self.at(x, y) != other.at(x, y) for y in range(top, bottom) for x in range(left, right))
