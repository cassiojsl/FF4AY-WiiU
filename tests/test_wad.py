import hashlib
import os
import struct
import sys
import tempfile
import unittest
from unittest import mock

sys.path.insert(0, os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'tools'))
import extract
from wad import Wad, WadError, aes, decompress

KEY = bytes(range(16))
TITLE_KEY = bytes(range(16, 32))
GAME, DLC = '0001000157463445', '0001000577463445'


def padded(data, size=64):
    return data + bytes(-len(data) % size)


def make_wad(title, contents, key=KEY):
    """A WAD as the shop makes it: ticket with the encrypted title key, TMD with the hashes, encrypted contents."""
    ticket = bytearray(0x2A4)
    ticket[0x1DC:0x1E4] = bytes.fromhex(title)
    ticket[0x1BF:0x1CF] = aes(key, bytes.fromhex(title) + bytes(8), TITLE_KEY, encrypt=True)
    tmd = bytearray(0x1E4)
    tmd[0x18C:0x194] = bytes.fromhex(title)
    tmd[0x1DE:0x1E0] = struct.pack('>H', len(contents))
    body = b''
    for index, data in enumerate(contents):
        tmd += struct.pack('>IHHQ', index, index, 1, len(data)) + hashlib.sha1(data).digest()
        body += padded(aes(TITLE_KEY, struct.pack('>H', index) + bytes(14), padded(data, 16), encrypt=True))
    header = struct.pack('>I2sH6I', 32, b'Is', 0, 0, 0, len(ticket), len(tmd), len(body), 0)
    return padded(header) + padded(bytes(ticket)) + padded(bytes(tmd)) + body


class WadTest(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.folder = folder.name

    def file(self, name, data):
        path = os.path.join(self.folder, name)
        with open(path, 'wb') as f:
            f.write(data)
        return path

    def test_contents_round_trip(self):
        path = self.file('a.wad', make_wad(GAME, [b'hello', bytes(100)]))
        self.assertEqual([c[3] for c in Wad(path).contents(KEY)], [b'hello', bytes(100)])

    def test_title(self):
        self.assertEqual(Wad(self.file('a.wad', make_wad(GAME, [b'x']))).title, GAME)

    def test_wrong_key(self):
        path = self.file('a.wad', make_wad(GAME, [b'hello']))
        with self.assertRaises(WadError):
            list(Wad(path).contents(bytes(16)))

    def test_truncated(self):
        data = make_wad(GAME, [b'hello', bytes(1000)])
        for size in (10, 0x100, len(data) // 2, len(data) - 512):
            with self.subTest(size=size), self.assertRaises(WadError):
                list(Wad(self.file('cut.wad', data[:size])).contents(KEY))

    def test_decompress(self):
        # "ab", then 6 bytes copied from 2 back
        self.assertEqual(decompress(b'\x11\x08\0\0' + b'\x20ab\x50\x01'), b'abababab')

    def test_order_does_not_matter(self):
        game = self.file('g.wad', make_wad(GAME, [b'x']))
        dlc = self.file('d.wad', make_wad(DLC, [b'y']))
        self.assertEqual(set(extract.sort_wads([dlc, game])), {GAME, DLC})
        self.assertEqual(set(extract.sort_wads([game, dlc])), {GAME, DLC})

    def test_dlc_is_optional_but_not_the_game(self):
        game = self.file('g.wad', make_wad(GAME, [b'x']))
        dlc = self.file('d.wad', make_wad(DLC, [b'y']))
        self.assertEqual(set(extract.sort_wads([game])), {GAME})
        with self.assertRaises(WadError):
            extract.sort_wads([dlc])

    def test_failure_leaves_nothing(self):
        wads = extract.sort_wads([self.file('g.wad', make_wad(GAME, [b'x', b'not the game']))])
        out = os.path.join(self.folder, 'orig')
        for key in (bytes(16), KEY):  # wrong key; right key, wrong executable
            with self.assertRaises(WadError):
                extract.extract(wads, key, out)
            self.assertEqual(os.listdir(self.folder), ['g.wad'])

    def test_a_busy_folder_keeps_the_old_extraction(self):
        out = os.path.join(self.folder, 'orig')
        os.makedirs(os.path.join(out, 'content'))
        old = [self.file(os.path.join('orig', n), b'old') for n in ('a.app', os.path.join('content', 'b.app'), 'main.dol')]
        program = b'a program'
        packed = b'\x11' + len(program).to_bytes(3, 'little') + b'\0' + program[:8] + b'\0' + program[8:]
        wads = extract.sort_wads([self.file('g.wad', make_wad(GAME, [b'x', packed]))])
        with mock.patch.object(extract, 'MAIN_DOL', hashlib.sha1(program).hexdigest()):
            with open(old[2], 'rb'):  # As an antivirus would.
                with self.assertRaises(OSError):
                    extract.extract(wads, KEY, out)
            self.assertTrue(all(map(os.path.exists, old)))
            extract.extract(wads, KEY, out)
        self.assertEqual(sorted(os.listdir(out)), ['content', 'main.dol'])
        self.assertEqual(sorted(os.listdir(self.folder)), ['g.wad', 'orig'])


if __name__ == '__main__':
    unittest.main()
