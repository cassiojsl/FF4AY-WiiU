# Around two functions of the title that take the game's state in r3: fn_80033A8C acts on the buttons, fn_80041294 draws.
# config/patches.txt sends their first instruction here.
.text
.globl g_title_update
g_title_update:
  stwu 1, -0x10(1)
  mflr 0
  stw 0, 0x14(1)
  stw 3, 0x8(1)
  bl options_update
  cmpwi 3, 0
  lwz 3, 0x8(1)
  lwz 0, 0x14(1)
  mtlr 0
  addi 1, 1, 0x10
  bne g_title_draw  # Its own turn ends with that.
  stwu 1, -0x210(1)
  b g_fn_80033A8C + 4

.globl g_title_draw
g_title_draw:
  stwu 1, -0x10(1)
  mflr 0
  stw 0, 0x14(1)
  stw 3, 0x8(1)
  bl options_list
  lwz 3, 0x8(1)
  bl 1f
  lwz 3, 0x8(1)
  bl options_draw
  lwz 0, 0x14(1)
  mtlr 0
  addi 1, 1, 0x10
  blr
1:
  stwu 1, -0x1a0(1)
  b g_fn_80041294 + 4

# The game's Settings in a story: fn_8004F7B4 takes the screen in r3, and ends by drawing it with fn_8005A854.
.globl g_settings_screen
g_settings_screen:
  stwu 1, -0x10(1)
  mflr 0
  stw 0, 0x14(1)
  stw 3, 0x8(1)
  bl settings_screen_update
  cmpwi 3, 0
  lwz 3, 0x8(1)
  bne 1f
  bl 2f
  b 3f
1:
  bl g_fn_8005A854
3:
  lwz 3, 0x8(1)
  bl settings_screen_menu
  lwz 0, 0x14(1)
  mtlr 0
  addi 1, 1, 0x10
  blr
2:
  stwu 1, -0x10(1)
  b g_fn_8004F7B4 + 4
