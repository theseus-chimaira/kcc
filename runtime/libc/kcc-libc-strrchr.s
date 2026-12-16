; Find the last matching unsigned 9-bit character, including NUL.
        .text
        .globl strrchr
strrchr:
        andi 2,777
        setz 3,
strrchr_loop:
        ldb 4,1
        camn 4,2
         move 3,1
        jumpe 4,strrchr_done
        ibp 1
        jrst strrchr_loop
strrchr_done:
        move 1,3
        popj 17,
