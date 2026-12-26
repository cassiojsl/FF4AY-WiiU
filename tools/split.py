"""Turn orig/main.dol into build/game/game.o: relocatable, every symbol with the prefix g_, and the functions of
config/replace.txt weak, so that the ones of the same name in src/ take their place.

Usage:  python tools/split.py
"""
import glob
import json
import os
import re
import subprocess
import sys
import tempfile

import hooks
import make_fifo
import recipe

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DEVKITPRO = r'C:\devkitPro'
TOOL = os.path.join(DEVKITPRO, 'devkitPPC', 'bin', 'powerpc-eabi-')
PLAN = os.path.join(ROOT, 'config', 'WF4E', 'library_plan.txt')
REPLACE = os.path.join(ROOT, 'config', 'replace.txt')
PATCHES = os.path.join(ROOT, 'config', 'patches.txt')
FIFO = os.path.join(ROOT, 'config', 'fifo.txt')
FIFO_CODE = os.path.join(ROOT, 'build', 'fifo.S')
GAME = os.path.join(ROOT, 'build', 'game', 'game.o')
ORIGINS = os.path.join(ROOT, 'build', 'game', 'origins.json')  # Where in the Wii's memory each piece of it was.


def read_plan(path):
    """{function: 'replace', 'recompile' or 'stub'}"""
    plan = {}
    with open(path, encoding='utf-8') as f:
        for line in f:
            if line.strip() and line[0] != '#':
                plan[line.split()[-1]] = line.split()[2]
    return plan


def read_replaced(path=REPLACE):
    with open(path, encoding='utf-8') as f:
        return {line.split('#')[0].strip() for line in f} - {''}


def read_patches(lines):
    """{address: (instruction, replacement)} from lines of `address | instruction | replacement`."""
    patches = {}
    for line in lines:
        if line.split('#')[0].strip():
            address, old, new = (part.strip() for part in line.split('#')[0].split('|'))
            patches[address] = old, new
    return patches


def patch(asm, patches):
    """The assembly of dtk with the patches that fall in it, which are taken out of `patches`."""
    lines = asm.split('\n')
    for i, line in enumerate(lines):
        if line.startswith('/* ') and line[3:11] in patches:
            old, new = patches[line[3:11]]
            before, _, instruction = line.partition('\t')
            if instruction != old:
                raise ValueError('%s holds %r, not %r' % (line[3:11], instruction, old))
            lines[i] = before + '\t' + new
            del patches[line[3:11]]
    return '\n'.join(lines)


def redirect(asm, functions):
    """The assembly of dtk with the writes of these functions to the graphics chip turned into calls, and which: {(instruction, register)}"""
    lines, names, function, bases, saved = asm.split('\n'), set(), None, set(), False
    for i, line in enumerate(lines):
        if line.startswith('.fn '):
            function, bases, saved = line[4:].split(',')[0], set(), False
        before, _, instruction = line.partition('\t')
        if function not in functions or not instruction:
            continue
        saved |= instruction.startswith('mflr ')
        base = re.fullmatch(r'lis (r\d+), 0xcc01', instruction)
        if base:
            bases.add(base[1])
        write = re.fullmatch(r'(st\w+) ([rf]\d+), -0x8000\((r\d+)\)', instruction)
        if write and write[3] in bases:
            if not saved:
                raise ValueError('%s does not save its link register' % function)
            names.add((write[1], write[2]))
            lines[i] = '%s\tbl fifo_%s_%s' % (before, write[1], write[2])
    return '\n'.join(lines), names


def patched(objects, folder, out):
    """The objects, with those that config/patches.txt and config/fifo.txt change assembled again in `out`. Writes build/fifo.S."""
    os.makedirs(out, exist_ok=True)
    with open(PATCHES, encoding='utf-8') as f:
        patches = read_patches(f)
    ours = hooks.patches()
    if set(ours) & set(patches):
        raise ValueError('patched and hooked: %s' % ' '.join(set(ours) & set(patches)))
    patches.update(ours)
    result, functions, names = [], read_replaced(FIFO), set()
    for path in objects:
        name = os.path.splitext(os.path.basename(path))[0]
        with open(os.path.join(folder, 'asm', name + '.s'), encoding='utf-8') as f:
            asm = f.read()
        changed, used = redirect(asm, functions)
        names |= used
        if used or patches and any('/* %s ' % a in asm for a in patches):
            source, path = os.path.join(out, name + '.s'), os.path.join(out, name + '.o')
            with open(source, 'w', encoding='utf-8', newline='\n') as f:
                f.write(patch(changed, patches))
            subprocess.run([TOOL + 'as', '-mgekko', '-I', os.path.join(folder, 'include'), source, '-o', path], check=True)
        result.append(path)
    with open(FIFO_CODE, 'w', newline='\n') as f:
        f.write(make_fifo.generate(names))
    if patches:
        raise ValueError('patches of no code: %s' % ' '.join(patches))
    hooks.write(folder)
    return result


def prepare(objects, out, replaced):
    os.makedirs(os.path.dirname(out), exist_ok=True)
    with tempfile.TemporaryDirectory(dir=os.path.dirname(out)) as work:
        listing, names, whole, weak = (os.path.join(work, n) for n in ('objects', 'names', 'whole.o', 'weak.o'))
        with open(listing, 'w') as f:  # Too many for a command line of Windows.
            f.writelines('"%s"\n' % o.replace('\\', '/') for o in objects)
        with open(names, 'w') as f:
            f.writelines(n + '\n' for n in sorted(replaced))
        subprocess.run([TOOL + 'ld', '-r', '-Map=' + out + '.map', '@' + listing, '-o', whole], check=True)
        subprocess.run([TOOL + 'objcopy', '--globalize-symbols=' + names, '--weaken-symbols=' + names, whole, weak], check=True)
        subprocess.run([TOOL + 'objcopy', '--prefix-symbols=g_', weak, out], check=True)


def main():
    folder = os.path.join(ROOT, 'build', 'split')
    subprocess.run([os.path.join(ROOT, 'bin', 'dtk.exe'), 'dol', 'split', '--no-update', 'config/WF4E/config.yml', folder], check=True, cwd=ROOT)
    objects = sorted(glob.glob(os.path.join(folder, 'obj', '*.o')))
    prepare(patched(objects, folder, os.path.join(ROOT, 'build', 'patched')), GAME, read_replaced())
    with open(ORIGINS, 'w') as f:
        json.dump(recipe.origins(GAME + '.map', os.path.join(folder, 'asm')), f)


if __name__ == '__main__':
    sys.exit(main())
