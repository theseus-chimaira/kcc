; Copy at most count 9-bit characters; pad remaining bytes with NUL.
; A zero count touches neither input nor output.
        .text
        .globl strncpy
strncpy:
        jumpe 3,strncpy_done
        move 4,1
        add 2,[0110000,,0]
        add 4,[0110000,,0]
strncpy_copy:
        ildb 5,2
        jumpe 5,strncpy_pad
        idpb 5,4
        sojg 3,strncpy_copy
        popj 17,
strncpy_pad:
        idpb 5,4
        sojg 3,strncpy_pad
strncpy_done:
        popj 17,
