"""Stand-ins for the functions of config/replace.txt that src/ does not have yet: each logs its first call and returns 0."""


def generate(replaced, defined):
    lines = ['// Made by tools/make_stubs.py', '#include "log.h"', '']
    for name in sorted(replaced):
        if 'g_' + name not in defined:
            lines.append('int g_%s(void) { static int told; if (!told) { told = 1; log_line("stub %s"); } return 0; }' % (name, name))
    return '\n'.join(lines) + '\n'
