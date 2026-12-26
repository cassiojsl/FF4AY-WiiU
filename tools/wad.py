"""Read WiiWare WAD files. Adapted from tools/from_wad.py of ff4tay-pixel/ff4tay-recomp (GPL-3.0)."""
import ctypes
import hashlib
import struct


class WadError(Exception):
    pass


def aes(key, iv, data, encrypt=False):
    """AES-128-CBC without padding, by Windows itself (bcrypt.dll)."""
    lib = ctypes.WinDLL('bcrypt')
    wide, pointer, number = ctypes.c_wchar_p, ctypes.c_void_p, ctypes.c_ulong
    lib.BCryptOpenAlgorithmProvider.argtypes = [pointer, wide, wide, number]
    lib.BCryptSetProperty.argtypes = [pointer, wide, pointer, number, number]
    lib.BCryptGenerateSymmetricKey.argtypes = [pointer, pointer, pointer, number, pointer, number, number]
    work = lib.BCryptEncrypt if encrypt else lib.BCryptDecrypt
    work.argtypes = [pointer, pointer, number, pointer, pointer, number, pointer, number, pointer, number]
    lib.BCryptDestroyKey.argtypes = [pointer]
    lib.BCryptCloseAlgorithmProvider.argtypes = [pointer, number]

    def check(status):
        if status:
            raise WadError('Windows could not decrypt (0x%08X)' % (status & 0xFFFFFFFF))
    algorithm, handle, done = pointer(), pointer(), number()
    check(lib.BCryptOpenAlgorithmProvider(ctypes.byref(algorithm), 'AES', None, 0))
    try:
        mode = ctypes.create_unicode_buffer('ChainingModeCBC')
        check(lib.BCryptSetProperty(algorithm, 'ChainingMode', mode, ctypes.sizeof(mode), 0))
        check(lib.BCryptGenerateSymmetricKey(algorithm, ctypes.byref(handle), None, 0, key, len(key), 0))
        vector, out = ctypes.create_string_buffer(iv, 16), ctypes.create_string_buffer(len(data))
        check(work(handle, data, len(data), None, vector, 16, out, len(data), ctypes.byref(done), 0))
        return out.raw[:done.value]
    finally:
        if handle:
            lib.BCryptDestroyKey(handle)
        lib.BCryptCloseAlgorithmProvider(algorithm, 0)


def decompress(data):
    """Nintendo's LZ77, type 0x11."""
    if data[:1] != b'\x11':
        raise WadError('the executable is not compressed as expected')
    size, at, out = int.from_bytes(data[1:4], 'little'), 4, bytearray()
    if not size:
        size, at = int.from_bytes(data[4:8], 'little'), 8
    try:
        while len(out) < size:
            flags = data[at]
            at += 1
            for bit in range(7, -1, -1):
                if len(out) >= size:
                    break
                if not flags >> bit & 1:
                    out.append(data[at])
                    at += 1
                    continue
                kind = data[at] >> 4
                if kind > 1:
                    count = kind + 1
                elif kind == 0:
                    count, at = ((data[at] & 15) << 4 | data[at + 1] >> 4) + 0x11, at + 1
                else:
                    count, at = ((data[at] & 15) << 12 | data[at + 1] << 4 | data[at + 2] >> 4) + 0x111, at + 2
                back = ((data[at] & 15) << 8 | data[at + 1]) + 1
                at += 2
                for _ in range(count):
                    out.append(out[-back])
    except IndexError:
        raise WadError('the executable is damaged') from None
    return bytes(out[:size])


def _round(size):
    return size + 63 & ~63


class Wad:
    def __init__(self, path):
        with open(path, 'rb') as f:
            self.data = data = f.read()
        self.path = path
        if len(data) < 64 or data[4:6] not in (b'Is', b'ib'):
            raise WadError('%s is not a WAD' % path)
        header, _, _, certificates, revoked, ticket, tmd, _, _ = struct.unpack('>I2sH6I', data[:32])
        at = _round(header) + _round(certificates) + _round(revoked)
        self.ticket = data[at:at + ticket]
        at += _round(ticket)
        self.tmd = data[at:at + tmd]
        self.start = at + _round(tmd)
        if len(self.ticket) < 0x2A4 or len(self.tmd) < 0x1E4:
            raise WadError('%s is cut short' % path)
        self.title = self.tmd[0x18C:0x194].hex()

    def contents(self, common_key):
        """(id, index, type, bytes) of each content, checked against the hash in the WAD."""
        key = aes(common_key, self.ticket[0x1DC:0x1E4] + bytes(8), self.ticket[0x1BF:0x1CF])
        at = self.start
        for i in range(struct.unpack('>H', self.tmd[0x1DE:0x1E0])[0]):
            entry = self.tmd[0x1E4 + 36 * i:0x1E4 + 36 * (i + 1)]
            if len(entry) < 36:
                raise WadError('%s is cut short' % self.path)
            number, index, kind, size = struct.unpack('>IHHQ', entry[:16])
            stored = self.data[at:at + (size + 15 & ~15)]
            if len(stored) < size:
                raise WadError('%s is cut short' % self.path)
            body = aes(key, entry[4:6] + bytes(14), stored)[:size]
            if hashlib.sha1(body).digest() != entry[16:]:
                raise WadError('content %d of %s is wrong: the common key is not the right one, or the WAD is damaged' % (index, self.path))
            yield number, index, kind, body
            at += _round(size)


def read_key(path):
    """The common key from a file of 16 bytes, or from BootMii's keys.bin."""
    with open(path, 'rb') as f:
        data = f.read(1025)
    if len(data) == 16:
        return data
    if len(data) == 1024:
        return data[0x114:0x124]
    raise WadError('%s is not a key: it has to have 16 bytes, or be the keys.bin of BootMii' % path)
