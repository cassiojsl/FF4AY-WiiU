"""The last test opens Cemu for a few seconds. Those on the game need tools/split.py to have run."""
import glob
import os
import sys
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, 'tools'))
import build
import make_fifo
import split

ASM = '''.fn draws, global
/* 80010000 0000C000  7C 08 02 A6 */\tmflr r0
/* 80010004 0000C004  3C C0 CC 01 */\tlis r6, 0xcc01
/* 80010008 0000C008  D0 26 80 00 */\tstfs f1, -0x8000(r6)
/* 8001000C 0000C00C  90 01 00 08 */\tstw r0, 0x8(r1)
/* 80010010 0000C010  90 07 80 00 */\tstw r0, -0x8000(r7)
/* 80010014 0000C014  B0 86 80 00 */\tsth r4, -0x8000(r6)
.endfn draws
'''


class FifoTest(unittest.TestCase):
    def test_redirects_only_writes_to_the_hardware(self):
        asm, names = split.redirect(ASM, {'draws'})
        self.assertEqual(names, {('stfs', 'f1'), ('sth', 'r4')})
        lines = [l.split('\t')[1] for l in asm.split('\n') if '\t' in l]
        self.assertEqual(lines, ['mflr r0', 'lis r6, 0xcc01', 'bl fifo_stfs_f1', 'stw r0, 0x8(r1)', 'stw r0, -0x8000(r7)', 'bl fifo_sth_r4'])

    def test_other_functions_stay(self):
        self.assertEqual(split.redirect(ASM, {'another'}), (ASM, set()))

    def test_refuses_a_function_that_would_lose_its_way_back(self):
        with self.assertRaisesRegex(ValueError, 'draws'):
            split.redirect(ASM.replace('mflr r0', 'nop'), {'draws'})

    def test_every_write_of_the_game(self):
        count, functions = 0, split.read_replaced(split.FIFO)
        self.assertEqual(len(functions), 8)
        for path in glob.glob(os.path.join(ROOT, 'build', 'split', 'asm', '*.s')):
            with open(path, encoding='utf-8') as f:
                count += split.redirect(f.read(), functions)[0].count('\tbl fifo_')
        self.assertEqual(count, 157)

    def test_vertices_in_cemu(self):
        with open(os.path.join(ROOT, 'build', 'fifo_test.S'), 'w') as f:
            f.write(make_fifo.generate({('stfs', 'f1'), ('stw', 'r31'), ('sth', 'r0'), ('sth', 'r12'), ('stw', 'r10'), ('stw', 'r11')}))
        path = build.build_test('vertices_test', ['tests/vertices_test.c', 'src/gx/vertices.c', 'src/log.c', 'tests/fifo_registers.S', 'build/fifo_test.S'])
        log = build.play(20, lambda log: 'vertices: ' in log, path)
        self.assertIn('vertices: ok', log)
        self.assertIn('gx: GXBegin 200', log)


if __name__ == '__main__':
    unittest.main()
