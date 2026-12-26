"""Makes build/hooks.S, by which config/hooks.txt has functions of ours called in the middle of the game's.

Each line of it is `address | instruction | how | function | target`:
  before   function(Regs *) runs, and then the instruction. If it returns 1, the game goes on at the target instead,
           which is what comes after the instruction if none is given. All registers can be read and changed.
  after    the instruction runs first. If the function returns 1, the game goes on at the target.
  whole    the instruction is the first of a function of the game. When that has ended, function(what it was given in r3) runs.
"""
import glob
import os
import re

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
HOOKS = os.path.join(ROOT, 'config', 'hooks.txt')
CODE = os.path.join(ROOT, 'build', 'hooks.S')
FRAME, FIRST, FLOATS = 0x120, 8, 0x98  # r0 to r31, and then cr, lr, ctr, xer: as Regs in src/mods/regs.h


def read_hooks(lines):
    hooks = []
    for line in lines:
        if line.split('#')[0].strip():
            parts = [p.strip() for p in line.split('#')[0].split('|')]
            if len(parts) == 4:
                parts.append('')
            address, instruction, how, function, target = parts
            if how not in ('before', 'after', 'whole') or not re.fullmatch(r'[0-9A-F]{8}', address):
                raise ValueError('not a hook: ' + line.strip())
            hooks.append((address, instruction, how, function, target))
    if len({h[0] for h in hooks}) != len(hooks):
        raise ValueError('two hooks at one address')
    return hooks


def patches():
    """As split.read_patches: the first instruction of each place turned into the way here."""
    with open(HOOKS, encoding='utf-8') as f:
        return {h[0]: (h[1], 'b hook_' + h[0]) for h in read_hooks(f)}


def places(folder, wanted):
    """{address: (function, how far into it)} of the game's code as dtk wrote it. Only the global ones can be reached."""
    found = {}
    for path in glob.glob(os.path.join(folder, 'asm', '*.s')):
        with open(path, encoding='utf-8') as f:
            text = f.read()
        if not any('/* %s ' % a in text for a in wanted):
            continue
        name = start = None
        for line in text.split('\n'):
            if line.startswith('.fn '):
                name, scope = (p.strip() for p in line[4:].split(','))
                start = None
            elif line.startswith('/* ') and name:
                address = line[3:11]
                start = start or int(address, 16)
                if address in wanted:
                    if scope != 'global':
                        raise ValueError('%s is in %s, which is not global' % (address, name))
                    found[address] = name, int(address, 16) - start
    missing = set(wanted) - set(found)
    if missing:
        raise ValueError('no code at ' + ' '.join(sorted(missing)))
    return found


def ours(instruction):
    return re.sub(r'\b((?:fn|lbl|jumptable)_[0-9A-F]{8}|[A-Z_][A-Za-z_]\w{3,})\b', r'g_\1', instruction)


def registers(instruction):
    return re.sub(r'\b([rf])(\d+)\b', r'\2', re.sub(r'\bcr(\d)\b', r'\1', instruction))


def generate(hooks, folder):

    where = places(folder, {h[0] for h in hooks} | {h[4] for h in hooks if h[4]})

    def at(address, more=0):
        name, offset = where[address]
        return 'g_%s + 0x%x' % (name, offset + more)
    save = ['stwu 1, -0x%x(1)' % FRAME, 'stw 0, %d(1)' % FIRST, 'stmw 2, %d(1)' % (FIRST + 8), 'addi 3, 1, 0x%x' % FRAME, 'stw 3, %d(1)' % (FIRST + 4)]
    for i, name in enumerate(('mfcr', 'mflr', 'mfctr', 'mfxer')):
        save += ['%s 3' % name, 'stw 3, %d(1)' % (FIRST + 4 * (32 + i))]
    save += ['stfd %d, %d(1)' % (i, FLOATS + 8 * i) for i in range(14)] + ['addi 3, 1, %d' % FIRST]
    load = ['lfd %d, %d(1)' % (i, FLOATS + 8 * i) for i in range(14)]
    for i, name in enumerate(('mtcr', 'mtlr', 'mtctr', 'mtxer')):
        load += ['lwz 3, %d(1)' % (FIRST + 4 * (32 + i)), '%s 3' % name]
    load += ['lwz 0, %d(1)' % FIRST, 'lmw 2, %d(1)' % (FIRST + 8), 'addi 1, 1, 0x%x' % FRAME]
    out = ['# Made by tools/hooks.py from config/hooks.txt.', '.text']
    for address, instruction, how, function, target in hooks:
        name, code = 'g_hook_' + address, registers(ours(instruction))
        out += ['.globl ' + name, name + ':']
        on, away = 'b ' + at(address, 4), 'b ' + (at(target) if target else at(address, 4))
        if how == 'whole':
            if where[address][1]:
                raise ValueError(address + ' is not where a function begins')
            out += ['stwu 1, -0x20(1)', 'mflr 0', 'stw 0, 0x24(1)', 'stw 3, 0x8(1)', 'bl 1f', 'stw 3, 0xc(1)', 'stw 4, 0x10(1)', 'lwz 3, 0x8(1)', 'bl ' + function,
                    'lwz 3, 0xc(1)', 'lwz 4, 0x10(1)', 'lwz 0, 0x24(1)', 'mtlr 0', 'addi 1, 1, 0x20', 'blr', '1:', code, on]
            continue
        out += ([code] if how == 'after' else []) + save + ['bl ' + function, 'cmpwi 3, 0', 'bne 1f'] + load + ([code] if how == 'before' else []) + [on, '1:'] + load + [away]
    return '\n'.join(out) + '\n'


def write(folder):
    with open(HOOKS, encoding='utf-8') as f:
        text = generate(read_hooks(f), folder)
    with open(CODE, 'w', newline='\n') as f:
        f.write(text)
