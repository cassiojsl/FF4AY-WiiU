"""The code that takes the place of each kind of write to the graphics chip: the value goes to where fifo_cursor points."""
SIZES = {'stfs': 4, 'stw': 4, 'sth': 2, 'stb': 1}


def generate(names):
    """Assembly with g_fifo_<instruction>_<register> for each pair. They leave every register as it was, but the link."""
    out = ['// Made by tools/make_fifo.py']
    for op, register in sorted(names):
        work = [r for r in range(3, 13) if 'r%d' % r != register][:3]
        a, b, c = work
        out.append('''
  .section .text.g_fifo_{op}_{reg}, "ax"
  .globl g_fifo_{op}_{reg}
  .type g_fifo_{op}_{reg}, @function
g_fifo_{op}_{reg}:
  stwu 1, -32(1)
  stw {a}, 8(1)
  stw {b}, 12(1)
  stw {c}, 16(1)
  mfcr {c}
  lis {a}, fifo_cursor@ha
  lwz {b}, fifo_cursor@l({a})
  lis {a}, fifo_end@ha
  lwz {a}, fifo_end@l({a})
  cmplw {b}, {a}
  bge 1f
  {op} {number}, 0({b})
  addi {b}, {b}, {size}
  lis {a}, fifo_cursor@ha
  stw {b}, fifo_cursor@l({a})
1:
  mtcrf 0xFF, {c}
  lwz {a}, 8(1)
  lwz {b}, 12(1)
  lwz {c}, 16(1)
  addi 1, 1, 32
  blr'''.format(op=op, reg=register, number=register[1:], size=SIZES[op], a=a, b=b, c=c))
    return '\n'.join(out) + '\n'
