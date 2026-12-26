# uint32_t game_enter(void *function, uint32_t first, uint32_t second)
    .text
    .globl game_enter
    .type game_enter, @function
game_enter:
    stwu 1, -24(1)
    mflr 0
    stw 0, 28(1)
    stw 2, 8(1)
    stw 13, 12(1)
    lis 2, _SDA2_BASE_@ha
    addi 2, 2, _SDA2_BASE_@l
    lis 13, _SDA_BASE_@ha
    addi 13, 13, _SDA_BASE_@l
    mtctr 3
    mr 3, 4
    mr 4, 5
    bctrl
    lwz 2, 8(1)
    lwz 13, 12(1)
    lwz 0, 28(1)
    mtlr 0
    addi 1, 1, 24
    blr
    .size game_enter, .-game_enter
