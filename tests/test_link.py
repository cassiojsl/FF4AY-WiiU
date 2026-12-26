"""Checks build/ff4tay.elf: run tools/build.py first."""
import os
import subprocess
import sys
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, 'tools'))
from elf import Elf
from split import TOOL, read_replaced


class LinkTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.elf = Elf(os.path.join(ROOT, 'build', 'ff4tay.elf'))

    def section(self, name):
        return next(s for s in self.elf.sections if s.name == name)

    def test_nothing_written_is_thrown_away(self):
        """The game drops what it has in the cache where the Wii's chips wrote. Here the processor writes it, the voices of the sound
        among them, and it would be lost on a console. Cemu has no such cache, so nothing else shows it."""
        code = subprocess.run([TOOL + 'objdump', '-d', '--disassemble=g_DCInvalidateRange', os.path.join(ROOT, 'build', 'ff4tay.elf')], capture_output=True, text=True, check=True).stdout
        self.assertIn('<g_DCInvalidateRange>:', code)
        self.assertNotRegex(code, r'\t(bl|b|bctr|dcbi)\b')

    def test_no_missing_replacements(self):
        weak = {s.name[2:] for s in self.elf.symbols if s.binding == 'weak' and s.name.startswith('g_')}
        self.assertEqual(weak & read_replaced(), set())

    def test_small_data_in_reach(self):
        for base, names in (('_SDA_BASE_', ('.sdata', '.sbss')), ('_SDA2_BASE_', ('.sdata2', '.sbss2'))):
            at = self.elf.symbol(base).value
            for s in map(self.section, names):
                self.assertGreater(s.size, 0)
                self.assertGreaterEqual(s.address, at - 0x8000)
                self.assertLess(s.address + s.size, at + 0x8000)

    def test_only_the_game_uses_small_data(self):
        """The registers r2 and r13 hold the game's bases, so our code must not count on them."""
        game = self.section('.game_text')
        for s in self.elf.sections:
            if s.flags & 4 and s.name == '.text':
                self.assertNotEqual(s.index, game.index)
                used = [r for r in self.elf.relocations(s) if r.type == 109]
                self.assertEqual(used, [])

    def test_loader_leaves_small_data_alone(self):
        """The system's loader would work these out again from bases of its own."""
        rpx = Elf(os.path.join(ROOT, 'build', 'ff4tay.loaded.elf'))
        self.assertEqual([r for s in rpx.sections for r in rpx.relocations(s) if r.type == 109], [])
        self.assertTrue(any(r.type == 109 for s in self.elf.sections for r in self.elf.relocations(s)))


if __name__ == '__main__':
    unittest.main()
