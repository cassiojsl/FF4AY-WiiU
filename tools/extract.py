"""Extract the game from the player's own WADs into orig/.

Usage:  python tools/extract.py game.wad [dlc.wad]      (in any order; the common key is keys/common-key.bin)
"""
import glob
import hashlib
import os
import sys
import tempfile

from wad import Wad, WadError, decompress, read_key

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
GAME, DLC = '0001000157463445', '0001000577463445'
PROGRAM_INDEX = 1  # The content with the executable, compressed.
MAIN_DOL = 'd95626c0fd165f12378475a2e29685ad0b4f6ca4'


def own_wads(folder):
    """The WADs there of the American version, which is the one the port is made for. There may be others."""
    paths = sorted(p for p in glob.glob(os.path.join(folder, '*')) if p.lower().endswith('.wad'))
    return [p for p in paths if Wad(p).title in (GAME, DLC)]


def sort_wads(paths):
    """{title: Wad}. The DLC is optional, the game is not."""
    wads = {}
    for path in paths:
        wad = Wad(path)
        if wad.title not in (GAME, DLC):
            raise WadError('%s is another title (%s)' % (path, wad.title))
        wads[wad.title] = wad
    if GAME not in wads:
        raise WadError('none of these is the American version of the game (WF4E)')
    return wads


def extract(wads, common_key, out):
    """main.dol and content/<title>/<index>.app in `out`, which appears only once everything has worked."""
    parent = os.path.dirname(os.path.abspath(out))
    with tempfile.TemporaryDirectory(prefix='extract-', dir=parent) as work:
        fresh = os.path.join(work, 'orig')
        for title, wad in wads.items():
            folder = os.path.join(fresh, 'content', title)
            os.makedirs(folder)
            for _, index, _, body in wad.contents(common_key):
                with open(os.path.join(folder, '%08x.app' % index), 'wb') as f:
                    f.write(body)
                if title == GAME and index == PROGRAM_INDEX:
                    program = decompress(body)
                    if hashlib.sha1(program).hexdigest() != MAIN_DOL:
                        raise WadError('this is another version of the game: its executable is not the expected one')
                    with open(os.path.join(fresh, 'main.dol'), 'wb') as f:
                        f.write(program)
        if not os.path.exists(os.path.join(fresh, 'main.dol')):
            raise WadError('the WAD of the game has no executable')
        old = os.path.join(work, 'old')
        if os.path.exists(out):
            os.rename(out, old)  # All or nothing: it fails if a file in there is in use.
        try:
            os.rename(fresh, out)
        except OSError:
            if os.path.exists(old):
                os.rename(old, out)
            raise


def main(arguments):
    paths = [p for a in arguments for p in (glob.glob(a) if '*' in a else [a])]
    if not paths:
        sys.exit(__doc__)
    try:
        extract(sort_wads(paths), read_key(os.path.join(ROOT, 'keys', 'common-key.bin')), os.path.join(ROOT, 'orig'))
    except (WadError, OSError) as error:
        sys.exit('stop: %s' % error)
    print('extracted to orig/')


if __name__ == '__main__':
    main(sys.argv[1:])
