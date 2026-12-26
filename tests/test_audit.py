import os
import subprocess
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'tools'))
import split
from audit import reachable, scan


class AuditTest(unittest.TestCase):
    def scan(self, code='blr', data='.long 0', replaced=()):
        with tempfile.TemporaryDirectory() as folder:
            source, out = os.path.join(folder, 'a.s'), os.path.join(folder, 'a.o')
            with open(source, 'w') as f:
                f.write('.text\n.globl g_f\n.type g_f,@function\ng_f:\n%s\n.size g_f,.-g_f\n.data\n.globl g_d\n.type g_d,@object\ng_d:\n%s\n.size g_d,.-g_d\n'
                        % (code.replace(';', '\n'), data))
            subprocess.run([split.TOOL + 'as', '-mgekko', '-mregnames', source, '-o', out], check=True)
            return scan(out, set(replaced))

    def kinds(self, *arguments, **options):
        return [f.kind for f in self.scan(*arguments, **options)]

    def test_absolute_ram_address_in_code(self):
        found, = self.scan('lis r3,0x801C; addi r3,r3,0x100; blr')
        self.assertEqual((found.kind, found.function, found.value), ('code-address', 'f', 0x801C0100))

    def test_low_memory(self):
        found, = self.scan('lis r3,-0x8000; lwz r3,0xF8(r3); blr')
        self.assertEqual((found.kind, found.value), ('code-address', 0x800000F8))

    def test_relocated_address_is_fine(self):
        self.assertEqual(self.kinds('lis r3,g_d@ha; addi r3,r3,g_d@l; blr'), [])

    def test_pointer_in_data(self):
        found, = self.scan(data='.long 1, 0x801CBAC0')
        self.assertEqual((found.kind, found.function, found.offset), ('data-address', 'd', 4))

    def test_relocated_pointer_in_data_is_fine(self):
        self.assertEqual(self.kinds(data='.long g_f'), [])

    def test_hardware(self):
        found, = self.scan('lis r3,0xCC01-0x10000; stb r0,-0x8000(r3); blr')
        self.assertEqual((found.kind, found.value), ('hardware', 0xCC008000))

    def test_privileged(self):
        for code in ('mtmsr r3', 'mfmsr r3', 'rfi', 'mtspr 1008,r3', 'mfspr r3,1008', 'mtspr 912,r3', 'mtspr 22,r3', 'dcbi 0,r3', 'dcbz_l 0,r3'):
            with self.subTest(code=code):
                self.assertEqual(self.kinds(code + '; blr'), ['privileged'])

    def test_ordinary_registers_are_fine(self):
        self.assertEqual(self.kinds('mflr r0; mtctr r0; mfxer r3; mftb r3; blr'), [])

    def test_replaced_functions_are_skipped(self):
        self.assertEqual(self.kinds('mtmsr r3; blr', replaced=['f']), [])

    def test_base_does_not_outlive_its_register(self):
        for clobber in ('li r3,0', 'mr r3,r5', 'add r3,r5,r6', 'rlwinm r3,r5,0,0,3', 'bl g_f'):
            with self.subTest(clobber=clobber):
                found = self.scan('lis r3,0x801C; %s; lwz r4,8(r3); blr' % clobber)
                self.assertEqual([(f.kind, f.value) for f in found], [('code-address', 0x801C0000)])

    def test_numbers_below_the_program_are_constants(self):
        self.assertEqual(self.kinds('lis r3,-0x8000; addi r3,r3,3; blr'), ['constant'])
        self.assertEqual(self.kinds('lis r3,-0x8000; blr'), ['constant'])

    def test_low_address_that_travels(self):
        for code in ('mr r4,r3; lwz r5,0xF8(r4)', 'li r4,0xF8; lwzx r5,r3,r4', 'li r4,0xF8; lwzx r5,r4,r3'):
            with self.subTest(code=code):
                self.assertIn('code-address', self.kinds('lis r3,-0x8000; %s; blr' % code))
        self.assertIn('argument', self.kinds('lis r3,-0x8000; addi r3,r3,0x3100; bl g_f; blr'))

    def test_all_the_hardware_and_memory(self):
        for high, kind in ((0xCD80, 'hardware'), (0x8130, 'code-address'), (0x9000, 'code-address'), (0xD000, 'code-address')):
            with self.subTest(high=hex(high)):
                self.assertEqual(self.kinds('lis r3,%d; lwz r4,8(r3); blr' % (high - 0x10000)), [kind])

    def test_physical_addresses(self):
        self.assertEqual(self.kinds('addis r3,r3,-0x8000; oris r4,r4,0x8000; blr'), ['conversion', 'conversion'])
        self.assertEqual(self.kinds('addis r0,r3,-0x8000; cmplwi r0,0; blr'), [])  # Is it 0x80000000? Not an address.
        self.assertEqual(self.kinds('addis r0,r3,-0x8000; stw r4,8(r1); cmplwi r0,0; blr'), [])
        self.assertEqual(self.kinds('addis r5,r3,-0x8000; stw r4,8(r5); cmplwi r5,0; blr'), ['conversion'])

    def test_other_addresses_in_data(self):
        self.assertEqual(self.kinds(data='.long 0x800000F8, 0xCC008000, 0xC0010000, 0x80000000'), ['data-address'] * 3)

    def test_small_data_without_relocation(self):
        self.assertEqual(self.kinds('lwz r3,8(r13); addi r4,r2,8; blr'), ['small-data', 'small-data'])
        self.assertEqual(self.kinds('fadds f0,f2,f1; fmuls f3,f13,f2; blr'), [])

    def test_reachable(self):
        code = '''.text
%s
.data
.type g_table,@object
g_table: .long g_c
.size g_table,.-g_table
''' % ''.join('.type g_%s,@function\ng_%s:\n%s\n.size g_%s,.-g_%s\n' % (n, n, body, n, n) for n, body in (
            ('main', 'bl g_a\nlis r3,g_table@ha\nblr'), ('a', 'bl g_lib\nblr'), ('lib', 'bl g_deep\nblr'),
            ('deep', 'blr'), ('c', 'blr'), ('dead', 'bl g_a\nblr')))
        code = code.replace('.text\n', '.text\n.globl g_main,g_a,g_lib,g_deep,g_c,g_dead,g_table\n')
        with tempfile.TemporaryDirectory() as folder:
            source, out = os.path.join(folder, 'a.s'), os.path.join(folder, 'a.o')
            with open(source, 'w') as f:
                f.write(code)
            subprocess.run([split.TOOL + 'as', '-mgekko', '-mregnames', source, '-o', out], check=True)
            self.assertEqual(set(reachable(out, {'lib'}, ['main'])), {'main', 'a', 'table', 'c'})
            self.assertEqual(reachable(out, set(), ['main'])['deep'], 'lib')


if __name__ == '__main__':
    unittest.main()
