"""The game left blank in the package, and the recipe to fill it in from the player's own copy. Run tools/build.py first."""
import os
import subprocess
import sys
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, 'tools'))
import build
import recipe
from elf import Elf
from split import DEVKITPRO, TOOL


class RecipeTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.whole = Elf(os.path.join(ROOT, 'build', 'ff4tay.elf'))
        cls.rpx = Elf(os.path.join(ROOT, 'build', 'ff4tay.rpx'))
        with open(os.path.join(ROOT, 'orig', 'main.dol'), 'rb') as f:
            cls.dol = f.read()
        cls.recipe = cls.rpx.at(cls.whole.symbol('recipe').value, recipe.SPACE)

    def memory(self, elf):
        return {name: bytearray(elf.bytes(next(s for s in elf.sections if s.name == name))) for name in recipe.PARTS}

    def test_same_memory(self):
        """Blank, plus the recipe, plus the player's copy: the game as it was linked."""
        filled = recipe.apply(self.memory(self.rpx), self.recipe, self.dol)
        whole = self.memory(self.whole)
        for name in recipe.PARTS:
            self.assertEqual(len(filled[name]), len(whole[name]), name)
            wrong = [i for i in range(0, len(whole[name]), 4) if filled[name][i:i + 4] != whole[name][i:i + 4]]
            self.assertEqual([hex(i) for i in wrong[:5]], [], '%s: %d words' % (name, len(wrong)))

    def test_nothing_of_the_game(self):
        """Every bit that comes from the player's copy is zero in the package."""
        memory, count = self.memory(self.rpx), 0
        for name, offset, _, mask in recipe.words(self.recipe):
            word = int.from_bytes(memory[name][offset:offset + 4], 'big')
            self.assertEqual(word & mask, 0, '%s+%x' % (name, offset))
            count += 1
        self.assertGreater(count * 4, 2000000)  # Of the 2.0 MB of code and data.

    def test_no_piece_of_the_game(self):
        """No 32 bytes in a row of the package are in the game's program, but those that the compiler and its library brought, the same
        as the game's own: how registers are saved, the powers of ten."""
        ours = []
        for name in ('libgcc.a', 'libc.a'):
            path = subprocess.run([TOOL + 'gcc', '-mcpu=750', '-meabi', '-mhard-float', '-print-file-name=' + name], capture_output=True, text=True, check=True).stdout.strip()
            with open(path, 'rb') as f:
                ours.append(f.read())
        with open(os.path.join(DEVKITPRO, 'portlibs', 'wiiu', 'lib', 'libcurl.a'), 'rb') as f:  # Both speak HTTP.
            ours.append(f.read())
        text = next(s for s in self.whole.sections if s.name == '.text').address
        saving = [s.value - text + i for i in range(-4, 24, 4) for s in self.whole.symbols if s.name.startswith(('_restfpr_', '_restgpr_', '_savefpr_', '_savegpr_'))]
        found = [f for f in recipe.shared(self.rpx, self.dol, 32, ours) if f[0] != '.strtab' and not (f[0] == '.text' and f[1] in saving)]
        found = [f for f in found if len({f[3][i:i + 8] for i in range(0, 64, 8)}) > 2]  # Functions of ours in a row that only return 0, as anywhere.
        trimmed = lambda f: bytes.fromhex(f[3]).strip(b'\0')  # The days before each month, in curl too, but there after something else.
        found = [f for f in found if not (len(trimmed(f)) > 16 and any(trimmed(f) in o for o in ours))]
        self.assertEqual(found, [])

    def test_no_names_of_the_game(self):
        self.assertEqual([s.name for s in self.rpx.symbols if s.name.startswith('g_')], [])
        self.assertFalse(any(b'g_ReadControllers' in self.rpx.bytes(s) for s in self.rpx.sections))

    def test_fills_on_the_console(self):
        log = build.play(30, lambda log: 'frame 60' in log or 'panic' in log)
        self.assertIn('game: filled in', log)
        self.assertIn('enter g_main', log)
        self.assertNotIn('panic', log)


if __name__ == '__main__':
    unittest.main()
