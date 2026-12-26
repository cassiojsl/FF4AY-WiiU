# In front of the game's two functions that take a text in r4: fn_800137BC draws it, fn_800140B4 measures it.
# config/patches.txt sends their first instruction here.
.macro through name, original, first, shadow
.globl \name
\name:
  stwu 1, -0x40(1)
  mflr 0
  stw 0, 0x44(1)
  stmw 24, 0x20(1)
  mr 24, 3
  mr 25, 5
  mr 26, 6
  mr 27, 7
  mr 28, 8
  mr 29, 9
  mr 30, 10
  mr 3, 4
  bl text_for
  mr 4, 3
  mr 3, 24
.if \shadow
  mr 31, 4
  mr 5, 25
  mr 6, 26
  mr 7, 27
  bl text_shadow
  mr 4, 31
  mr 3, 24
.endif
  mr 5, 25
  mr 6, 26
  mr 7, 27
  mr 8, 28
  mr 9, 29
  mr 10, 30
  lmw 24, 0x20(1)
  lwz 0, 0x44(1)
  mtlr 0
  addi 1, 1, 0x40
  \first
  b \original + 4
.endm
.text
through g_text_draw, g_fn_800137BC, "stwu 1, -0xb0(1)", 1
through g_text_measure, g_fn_800140B4, "stwu 1, -0x80(1)", 0

.globl text_draw_as_is
text_draw_as_is:
  stwu 1, -0xb0(1)
  b g_fn_800137BC + 4
