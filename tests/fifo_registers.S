// uint32_t fifo_registers(void): 0 if the calls that catch writes leave r0, r3 to r12, CR and CTR as they were.
  .text
  .globl fifo_registers
fifo_registers:
  mflr 0
  stw 0, 4(1)
  stwu 1, -32(1)
  stw 31, 8(1)
  li 0, 100
  mtctr 0
  .irp n, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12
  li \n, 100 + \n
  .endr
  cmpwi 0, 5
  cmpwi 7, 4, 500
  mfcr 31
  bl g_fifo_sth_r12
  bl g_fifo_stw_r10
  bl g_fifo_stw_r11
  bl g_fifo_sth_r0
  stw 0, 12(1)
  mfcr 0
  xor 31, 31, 0
  lwz 0, 12(1)
  xori 0, 0, 100
  or 31, 31, 0
  mfctr 0
  xori 0, 0, 100
  or 31, 31, 0
  .irp n, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12
  xori \n, \n, 100 + \n
  or 31, 31, \n
  .endr
  mr 3, 31
  lwz 31, 8(1)
  addi 1, 1, 32
  lwz 0, 4(1)
  mtlr 0
  blr

// void put_float(float), put_word(uint32_t), put_half(int): write as the game does.
  .macro put name, helper, move:vararg
  .globl \name
\name:
  mflr 0
  stw 0, 4(1)
  stwu 1, -16(1)
  stw 31, 8(1)
  \move
  bl \helper
  lwz 31, 8(1)
  addi 1, 1, 16
  lwz 0, 4(1)
  mtlr 0
  blr
  .endm
  put put_float, g_fifo_stfs_f1, nop
  put put_word, g_fifo_stw_r31, mr 31, 3
  put put_half, g_fifo_sth_r0, mr 0, 3
