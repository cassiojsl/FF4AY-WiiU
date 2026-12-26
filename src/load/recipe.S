# What tools/recipe.py puts here after the game is linked. SPACE there.
    .section .rodata.recipe, "a"
    .balign 4
    .globl recipe
    .type recipe, @object
recipe:
    .space 0x20000
    .size recipe, .-recipe
