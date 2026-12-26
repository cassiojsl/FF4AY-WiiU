"""src/gx/shaders/filter.h from filter.vert and filter.frag, by CafeGLSL (github.com/Exzap/CafeGLSL, MIT) in bin/cafeglsl. Only after changing those."""
import glob
import os
import subprocess
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
FOLDER = os.path.join(ROOT, 'src', 'gx', 'shaders')
KINDS = ('PLAIN', 'SOFT', 'LINES', 'CRT', 'GLOW', 'PAD')  # In the order of src/gx/draw.h.


def make(kind, folder):
    compiler = glob.glob(os.path.join(ROOT, 'bin', 'cafeglsl', '*', 'bin', 'glslcompiler.exe'))[0]
    with open(os.path.join(FOLDER, 'filter.frag'), encoding='utf-8') as f:
        first, rest = f.read().split('\n', 1)
    source, out = os.path.join(folder, kind + '.frag'), os.path.join(folder, kind + '.gsh')
    with open(source, 'w', newline='\n') as f:
        f.write(first + '\n#define ' + kind + '\n' + rest)
    done = subprocess.run([compiler, '--uniform-mode', 'register', '-vs', os.path.join(FOLDER, 'filter.vert'), '-ps', source, '-o', out], capture_output=True, text=True)
    if done.returncode or not os.path.exists(out):
        raise SystemExit(done.stdout + done.stderr)
    print(kind, (done.stdout + done.stderr).strip()[-300:])
    with open(out, 'rb') as f:
        return f.read()


if __name__ == '__main__':
    text = '// Made by tools/make_shaders.py from filter.vert and filter.frag.\n'
    with tempfile.TemporaryDirectory() as folder:
        for kind in KINDS:
            data = make(kind, folder)
            text += 'static const unsigned char __attribute__((aligned(32))) %s_gsh[] = {\n' % kind.lower()
            text += ''.join('  ' + ' '.join('0x%02x,' % b for b in data[i:i + 20]) + '\n' for i in range(0, len(data), 20)) + '};\n'
    with open(os.path.join(FOLDER, 'filter.h'), 'w', newline='\n') as f:
        f.write(text)
