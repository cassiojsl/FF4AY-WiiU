"""Build build/ff4tay.wuhb from build/game/game.o and src/.

Usage:  python tools/build.py [--run [seconds]]       (--run opens it in Cemu and prints the log; 20 seconds by default)
"""
import glob
import json
import os
import re
import shutil
import struct
import subprocess
import sys
import time
from concurrent.futures import ThreadPoolExecutor

import hooks
import words
import recipe
from elf import Elf
from extract import own_wads
from hidden import Hidden
from make_stubs import generate
from split import DEVKITPRO, FIFO_CODE, GAME, ORIGINS, ROOT, TOOL, read_replaced

BUILD = os.path.join(ROOT, 'build')
WUT = os.path.join(DEVKITPRO, 'wut')
CFLAGS = ['-mcpu=750', '-meabi', '-mhard-float', '-msdata=none', '-O2', '-g', '-Wall', '-Wextra', '-D__WIIU__', '-D__WUT__', '-ffunction-sections',
          '-I' + os.path.join(WUT, 'include'), '-I' + os.path.join(ROOT, 'src'), '-I' + os.path.join(WUT, 'usr', 'include'),
          '-I' + os.path.join(DEVKITPRO, 'portlibs', 'wiiu', 'include')]
R_PPC_EMB_SDA21 = 109
# A copy for the tests alone, so that they and the player's do not meet. A second, given here, runs others at the same time.
CEMU = os.path.join(BUILD, os.environ.get('FF4TAY_CEMU', 'cemu'))
SD = os.path.join(CEMU, 'portable', 'sdcard')
LOG, SCRIPT, SHOTS = (os.path.join(SD, n) for n in ('ff4tay.log', 'ff4tay-test.txt', 'ff4tay-*.bmp'))
LAST_LOG = os.path.join(SD, 'ff4tay-before.log')  # Of the run before.
SOUND = os.path.join(SD, 'ff4tay-sound.wav')
RECORDING = os.path.join(CEMU, 'sound.wav')
SETTINGS = os.path.join(SD, 'ff4tay.ini')
SETTINGS_LEFT = os.path.join(CEMU, 'settings.ini')  # As the last run left them.
SAVES = os.path.join(SD, 'ff4tay-test-save')  # The player's own is wiiu/apps/ff4tay/save, which no test opens.
PICTURES = os.path.join(CEMU, 'pictures')
APP = os.path.join(SD, 'wiiu', 'apps', 'ff4tay')  # Where the player puts the WADs and the key.
WUHB = os.path.join(BUILD, 'ff4tay.wuhb')
CONTENT = os.path.join(ROOT, 'assets', 'content')  # The translations, which go in it.


def run(*command):
    subprocess.run(command, check=True, cwd=ROOT, env=dict(os.environ, DEVKITPRO=DEVKITPRO.replace('\\', '/')))


def compile_one(source, *flags):
    out = os.path.join(BUILD, 'obj', os.path.relpath(source, ROOT).replace('\\', '_').replace('/', '_') + ''.join(flags) + '.o')
    run(TOOL + 'gcc', *CFLAGS, *flags, '-c', source, '-o', out)
    return out


def compile_all(sources):
    os.makedirs(os.path.join(BUILD, 'obj'), exist_ok=True)
    with ThreadPoolExecutor(4) as pool:
        return list(pool.map(compile_one, sorted(sources)))


LIBRARIES = ['-L' + os.path.join(WUT, 'usr', 'lib'), '-L' + os.path.join(DEVKITPRO, 'portlibs', 'wiiu', 'lib'), '-L' + os.path.join(WUT, 'lib'),
             '-L' + os.path.join(DEVKITPRO, 'portlibs', 'ppc', 'lib'),
             '-lmocha', '-lcurl', '-lmbedtls', '-lmbedx509', '-lmbedcrypto', '-lbrotlidec', '-lbrotlicommon', '-lz', '-lwut', '-lm']


def without_homes(data):
    """The same bytes, with dots for each folder of a user of Windows: a library may keep the name of the file it was compiled from."""
    return re.sub(rb'[A-Za-z]:[/\\]Users[/\\][^/\\\0]+', lambda found: b'.' * len(found[0]), data)


def link(name, objects, specs, content=None, title='Final Fantasy IV: The After Years', short='FF4 The After Years'):
    """build/<name>.wuhb, with the files of the folder `content`, if any."""
    elf, rpx, wuhb = (os.path.join(BUILD, name + end) for end in ('.elf', '.rpx', '.wuhb'))
    run(TOOL + 'gcc', '-mcpu=750', '-meabi', '-mhard-float', '-specs=' + specs, '-Wl,-Map,' + os.path.join(BUILD, name + '.map'), *objects,
        *LIBRARIES, '-o', elf)
    # Distances from r2 and r13: already right, and the system's loader would work them out from bases of its own.
    loaded = os.path.join(BUILD, name + '.loaded.elf')
    with open(loaded, 'wb') as f:
        f.write(Elf(elf).without_relocations(R_PPC_EMB_SDA21))
    if GAME in objects:
        with open(os.path.join(ROOT, 'orig', 'main.dol'), 'rb') as f, open(ORIGINS) as places:
            recipe.install(loaded, elf, f.read(), os.path.join(BUILD, name + '.map'), json.load(places))
    with open(loaded, 'rb') as f:
        data = f.read()
    with open(loaded, 'wb') as f:
        f.write(without_homes(data))
    run(os.path.join(DEVKITPRO, 'tools', 'bin', 'elf2rpl.exe'), loaded, rpx)
    run(os.path.join(DEVKITPRO, 'tools', 'bin', 'wuhbtool.exe'), rpx, wuhb, *(['--content=' + content] if content else []),
        '--icon=' + os.path.join(ROOT, 'assets', 'icon.png'), '--name=' + title, '--short-name=' + short)
    return wuhb


def build_test(name, sources):
    return link(name, compile_all(os.path.join(ROOT, *s.split('/')) for s in sources), os.path.join(WUT, 'share', 'wut.specs'))



def build():
    words.generate()
    objects = compile_all(p for end in ('*.c', '*.S') for p in glob.glob(os.path.join(ROOT, 'src', '**', end), recursive=True)) + [compile_one(FIFO_CODE), compile_one(hooks.CODE), compile_one(words.CODE)]
    defined = {s.name for o in objects for s in Elf(o).symbols if s.section and s.binding == 'global'}
    stubs = os.path.join(BUILD, 'stubs.c')
    with open(stubs, 'w') as f:
        f.write(generate(read_replaced(), defined))
    objects.append(compile_one(stubs))
    specs = os.path.join(BUILD, 'game.specs')  # Those of wut, with our linker script in place of its own.
    with open(os.path.join(WUT, 'share', 'wut.specs')) as f:
        text = f.read()
    theirs = '%:getenv(DEVKITPRO /wut/share/wut.ld)'
    if theirs not in text:
        sys.exit('stop: wut.specs is not as expected')
    with open(specs, 'w') as f:
        f.write(text.replace(theirs, 'link/game.ld'))
    return link('ff4tay', objects + [GAME], specs, CONTENT)


# What the port changes from the first start, as it is in the original. The tests play that, but for what they ask for.
ORIGINAL = ['fastwalk=0', 'keepquicksave=0', 'hiddenbands=0', 'battlebar=Original']


def clear_saves():
    if os.path.isfile(SAVES):
        os.remove(SAVES)
    shutil.rmtree(SAVES, ignore_errors=True)


def recording(path=RECORDING):
    """The left and right samples of a WAV of 16 bits, by default what the last run recorded."""
    with open(path, 'rb') as f:
        data = f.read()
    data = data[data.index(b'data') + 8:]
    data = struct.unpack('<%dh' % (len(data) // 4 * 2), data[:len(data) // 4 * 4])
    return data[0::2], data[1::2]


def provide():
    """The WADs and the key where the game looks for them, in the Cemu of the tests."""
    os.makedirs(APP, exist_ok=True)
    for path in own_wads(ROOT) + [os.path.join(ROOT, 'keys', 'common-key.bin')]:
        there = os.path.join(APP, os.path.basename(path))
        if not os.path.exists(there) or os.path.getsize(there) != os.path.getsize(path):
            shutil.copy(path, there)


def play(seconds, done=lambda log: False, wuhb=WUHB, pictures=False, script=None, settings=None, saves=None, sound=False, last=None):
    """Run in Cemu for so long, or until done(log). Returns the log. Only the Cemu opened here is closed.

    With pictures, returns (log, {name: path}) of those it wrote, moved to the folder pictures of this Cemu. A script (src/script.h) presses
    buttons and asks for pictures. Settings are for this run only: the player's own file is put back.
    The game starts without a save, or with the folder saves if it exists. What it leaves is then copied there.
    With a file for saves, it stands where the folder should be, and the game can't save.
    With last, that is the log a run before has left.
    Without sound nothing is heard, but a script can record it: recording() then has the last one."""
    for path in [LOG, SCRIPT, SOUND, RECORDING] + glob.glob(SHOTS):  # Ours, from a run before.
        if os.path.exists(path):
            os.remove(path)
    provide()
    mine = None
    if os.path.exists(SETTINGS):
        with open(SETTINGS, 'rb') as f:
            mine = f.read()
        os.remove(SETTINGS)
    process, log = None, ''
    clear_saves()
    if saves and os.path.isdir(saves):
        shutil.copytree(saves, SAVES)
    elif saves and os.path.isfile(saves):
        shutil.copy(saves, SAVES)
    try:
        with open(SETTINGS, 'w', newline='\n') as f:
            f.write('\n'.join(ORIGINAL) + '\n' + (settings or ''))
        with open(SCRIPT, 'w', newline='\n') as f:
            f.write('0 saves %s\n' % os.path.basename(SAVES) + ('0 loud\n' if sound else '') + (script or ''))
        if last:
            with open(LOG, 'w', newline='\n') as f:
                f.write(last)
        process = Hidden([os.path.join(CEMU, 'Cemu.exe'), '-g', wuhb], CEMU)
        end = time.time() + seconds
        while time.time() < end and process.poll() is None and not done(log):
            time.sleep(0.25)
            if os.path.exists(LOG):
                with open(LOG, encoding='utf-8', errors='replace') as f:
                    log = f.read()
    finally:
        if process:
            process.kill()
            process.wait()
        if os.path.exists(SCRIPT):
            os.remove(SCRIPT)
        if saves and os.path.isdir(SAVES):
            shutil.rmtree(saves, ignore_errors=True)
            shutil.copytree(SAVES, saves)
        clear_saves()
        if os.path.exists(SETTINGS):
            shutil.copy(SETTINGS, SETTINGS_LEFT)
        if os.path.exists(SOUND):
            shutil.move(SOUND, RECORDING)
        if mine is not None:
            with open(SETTINGS, 'wb') as f:
                f.write(mine)
        elif os.path.exists(SETTINGS):
            os.remove(SETTINGS)
    if not pictures:
        return log
    os.makedirs(PICTURES, exist_ok=True)
    found = {}
    for path in glob.glob(SHOTS):
        name = os.path.basename(path)[len('ff4tay-'):-len('.bmp')]
        found[name] = os.path.join(PICTURES, name + '.bmp')
        shutil.move(path, found[name])
    return log, found


if __name__ == '__main__':
    build()
    if '--run' in sys.argv:
        after = sys.argv[sys.argv.index('--run') + 1:]
        print(play(int(after[0]) if after else 20))
