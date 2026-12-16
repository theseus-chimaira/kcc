; Native 9-bit concatenation. As in TENEX string routines, prime
; the byte pointers once, then use ILDB/IDPB rather than LDB/IBP.
        .text
        .globl strcat
strcat:
        move 3,1
        add 3,[0110000,,0]
strcat_seek:
        ildb 4,3
        jumpn 4,strcat_seek
        add 3,[0110000,,0]
        add 2,[0110000,,0]
strcat_copy:
        ildb 4,2
        idpb 4,3
        jumpn 4,strcat_copy
        popj 17,
