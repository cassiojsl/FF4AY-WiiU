"""Makes build/ff4tay.zip, to be unpacked on the SD card: python tools/package.py, after tools/build.py.

It holds the program, the guide and the licences, and is not made if anything of the game, or of whoever makes it, would go along."""
import glob
import os
import re
import sys
import unittest
import zipfile

import build
from elf import Elf
from recipe import plain

ROOT, FOLDER, OUT = build.ROOT, 'wiiu/apps/ff4tay/', os.path.join(build.BUILD, 'ff4tay.zip')
PORTLIBS = os.path.join(build.DEVKITPRO, 'portlibs')
FILES = {
    'INSTALL.txt': (ROOT, 'docs', 'install.md'),
    'README.txt': (ROOT, 'README.md'),
    'LICENSE.txt': (ROOT, 'LICENSE'),
    'licenses/curl.txt': (PORTLIBS, 'wiiu', 'licenses', 'wiiu-curl', 'COPYING'),
    'licenses/mbedtls.txt': (PORTLIBS, 'wiiu', 'licenses', 'wiiu-mbedtls', 'LICENSE'),
    'licenses/brotli.txt': (PORTLIBS, 'ppc', 'licenses', 'ppc-brotli', 'LICENSE'),
    'licenses/zlib.txt': (PORTLIBS, 'ppc', 'licenses', 'ppc-zlib', 'LICENSE'),
    'licenses/im3d-shaders.txt': (ROOT, 'src', 'gx', 'shaders', 'LICENSE'),
    'licenses/font.txt': (ROOT, 'src', 'os', 'font', 'LICENSE'),
    'licenses/pixel-font.txt': (ROOT, 'src', 'os', 'font', 'PIXEL-LICENSE'),
    'licenses/classic-font.txt': (ROOT, 'src', 'os', 'font', 'CLASSIC-LICENSE'),
    'licenses/libmocha.txt': (ROOT, 'docs', 'libmocha-license.txt'),
}
MARGIN = 0x18000  # What the .wuhb may have besides the program: its names and pictures.


class Refused(Exception):
    pass


def translations():
    """{name: bytes} of what goes in the .wuhb besides the program."""
    found = {}
    for folder, _, names in os.walk(build.CONTENT):
        for name in names:
            path = os.path.join(folder, name)
            with open(path, 'rb') as f:
                found[os.path.relpath(path, build.CONTENT).replace(os.sep, '/')] = f.read()
    return found


def check_program(wuhb, rpx, others):
    """That the program in the .wuhb is the one that was checked, and that there is nothing else of any size but the translations."""
    if rpx not in wuhb:
        raise Refused('the .wuhb has another program than build/ff4tay.rpx')
    for name, data in others.items():
        if not re.fullmatch(r'(translations/(spanish|portuguese)|texts)/[a-z_]+\.txt', name) or data not in wuhb:
            raise Refused('%s is not a text of ours in the .wuhb' % name)
    more = len(wuhb) - len(rpx) - sum(map(len, others.values()))
    if more > MARGIN:
        raise Refused('the .wuhb has more than the program: %d bytes' % more)


def _keys():
    keys = []
    for path in glob.glob(os.path.join(ROOT, 'keys', '*.bin')):
        with open(path, 'rb') as f:
            keys.append(f.read(16))
    return [key for key in keys if len(key) == 16]


def parts():
    """Those of build/ff4tay.rpx, but for the compiler's routines that save registers, which every program of the time has."""
    program, whole = (Elf(os.path.join(build.BUILD, 'ff4tay' + end)) for end in ('.rpx', '.elf'))
    text, found = next(s for s in whole.sections if s.name == '.text').address, []
    for section in program.sections:
        data = bytearray(program.bytes(section))
        for symbol in whole.symbols if section.name == '.text' else ():
            if symbol.name.startswith(('_restfpr_', '_restgpr_', '_savefpr_', '_savegpr_')):
                at = symbol.value - text
                data[at - 4:at + 24] = bytes(28)
        found.append(bytes(data))
    return found


def contents():
    """The game's files, other than its program."""
    for path in glob.glob(os.path.join(ROOT, 'orig', 'content', '*', '*')):
        with open(path, 'rb') as f:
            yield f.read()


def check_parts(parts):
    """The parts of the program, unpacked: no key, and none of the samples of the game's files."""
    parts = b'\0'.join(parts)
    if any(key in parts for key in _keys()):
        raise Refused('the program has a key in it')
    if build.without_homes(parts) != parts:
        raise Refused('the program has the name of a folder of someone')
    pieces = {parts[at:at + 32] for at in range(0, len(parts) - 31, 4)}
    for data in contents():
        for at in range(0, len(data) - 36, max(len(data) // 5000, 4)):
            for piece in (data[at + i:at + i + 32] for i in range(4)):
                if piece in pieces and not plain(piece):
                    raise Refused("the program has something of the game's contents in it")


def is_blank():
    """Whether build/ff4tay.rpx has nothing of the game: what tests/test_recipe.py says."""
    sys.path.insert(0, os.path.join(ROOT, 'tests'))
    import test_recipe
    result = unittest.TestResult()
    unittest.defaultTestLoader.loadTestsFromModule(test_recipe).run(result)
    for _, text in result.errors + result.failures:
        print(text[-600:])
    return result.wasSuccessful() and result.testsRun > 0 and not result.skipped


def check_files(files):
    for name, data in files.items():
        if name.lower().endswith('.wad') or data[:8] in (b'\0\0\0\x20Is\0\0', b'\0\0\0\x20ib\0\0'):
            raise Refused('%s is a WAD' % name)
        if re.fullmatch(r'(save\d+|savesus|system|banner|data|common-key|sd-key|keys)\.bin(\..*)?', name.rsplit('/', 1)[-1], re.I):
            raise Refused('%s is something only the player has' % name)
        if any(key in data for key in _keys()):
            raise Refused('%s has a key in it' % name)


def make():
    with open(build.WUHB, 'rb') as f, open(os.path.join(build.BUILD, 'ff4tay.rpx'), 'rb') as g:
        wuhb, rpx = f.read(), g.read()
    others = translations()
    check_program(wuhb, rpx, others)
    check_files(others)
    check_parts(parts() + list(others.values()))
    if not is_blank():
        raise Refused('something of the game is in the program')
    files = {FOLDER + 'ff4tay.wuhb': wuhb}
    for name, path in FILES.items():
        with open(os.path.join(*path), 'rb') as f:
            files[FOLDER + name] = f.read()
    check_files(files)
    with zipfile.ZipFile(OUT, 'w', zipfile.ZIP_DEFLATED) as z:
        for name, data in files.items():
            z.writestr(name, data)
    return OUT


if __name__ == '__main__':
    print(make())
