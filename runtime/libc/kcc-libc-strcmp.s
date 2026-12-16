        .text
        .globl strcmp
; Compare unsigned 9-bit characters. Result in AC1, no stack use.
; AC2 and AC3 are the two advancing local byte pointers.
strcmp:
        move 3,1
strcmp_loop:
        ldb 1,3
        ldb 4,2
        sub 1,4
        jumpn 1,strcmp_done
        jumpe 4,strcmp_done
        ibp 3
        ibp 2
        jrst strcmp_loop
strcmp_done:
        popj 17,
