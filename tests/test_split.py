import os
import subprocess
import sys
import tempfile
import unittest
from collections import Counter

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, 'tools'))
import split
from elf import Elf

CALLER = '''
    .text
    .globl caller, OSReport
    .type caller, @function
    .type OSReport, @function
caller:
    bl OSReport
    blr
    .size caller, .-caller
OSReport:
    li 3, 1
    blr
    .size OSReport, .-OSReport
    .section .sdata, "aw"
    .globl small
small:
    .long caller
'''
OURS = '''
    .text
    .globl g_OSReport
    .type g_OSReport, @function
g_OSReport:
    li 3, 2
    blr
'''


class SplitTest(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.folder = folder.name

    def assemble(self, name, text):
        source, out = (os.path.join(self.folder, name + end) for end in ('.s', '.o'))
        with open(source, 'w') as f:
            f.write(text)
        subprocess.run([split.TOOL + 'as', '-mgekko', '-mregnames', source, '-o', out], check=True)
        return out

    def prepared(self):
        out = os.path.join(self.folder, 'game.o')
        split.prepare([self.assemble('caller', CALLER)], out, {'OSReport'})
        return out

    def test_plan_counts(self):
        plan = split.read_plan(os.path.join(ROOT, 'config', 'WF4E', 'library_plan.txt'))
        self.assertEqual(Counter(plan.values()), {'replace': 139, 'recompile': 71, 'stub': 39})
        self.assertEqual(plan['OSReport'], 'replace')

    def test_replacement_wins(self):
        out = os.path.join(self.folder, 'linked.elf')
        subprocess.run([split.TOOL + 'ld', '-e', '0', self.prepared(), self.assemble('ours', OURS), '-o', out], check=True)
        elf = Elf(out)
        caller, ours = elf.symbol('g_caller').value, elf.symbol('g_OSReport').value
        self.assertEqual(elf.branch_target(caller), ours)
        self.assertEqual(elf.word(ours), 0x38600002)  # li r3, 2

    def test_unlisted_function_is_kept(self):
        elf = Elf(self.prepared())
        self.assertEqual(elf.symbol('g_caller').binding, 'global')
        self.assertEqual(elf.symbol('g_OSReport').binding, 'weak')

    def test_sections_keep_their_names(self):
        self.assertIn('.sdata', [s.name for s in Elf(self.prepared()).sections])

    def test_patch(self):
        patches = split.read_patches(['# comment', '8000F884 | lis r4, 0x8000 | lis r4, g_low@ha', '', '8000F888 | blr | b other'])
        asm = '/* 8000F880 00  00 */\tli r3, 0x0\n/* 8000F884 04  00 */\tlis r4, 0x8000\n/* 8000F888 08  00 */\tblr\n'
        self.assertEqual(split.patch(asm, patches), asm.replace('lis r4, 0x8000', 'lis r4, g_low@ha').replace('blr', 'b other'))
        self.assertEqual(patches, {})  # each one used

    def test_patch_refuses_other_code(self):
        with self.assertRaises(ValueError):
            split.patch('/* 8000F884 04  00 */\tli r4, 0x1\n', split.read_patches(['8000F884 | blr | nop']))


class SoundTest(unittest.TestCase):
    """The game's own object: run tools/split.py first."""
    def test_sound_addresses(self):
        # The Wii's sound chip has addresses of its own; here they are the processor's, so nothing is added to them.
        import audit
        left = [f for f in audit.scan(split.GAME, split.read_replaced()) if f.kind == 'conversion' and ('AxVoice' in f.function or f.function == 'fn_8019E894')]
        self.assertEqual(left, [])


if __name__ == '__main__':
    unittest.main()
