; Native 9-bit strcpy, including the terminating NUL.
; AC1 retains the original destination. No stack frame.
        .text
        .globl strcpy
strcpy:
        move 3,1
        add 2,[0110000,,0]
        add 3,[0110000,,0]
strcpy_loop:
        ildb 4,2
        idpb 4,3
        jumpe 4,strcpy_done
        jrst strcpy_loop
strcpy_done:
        popj 17,
