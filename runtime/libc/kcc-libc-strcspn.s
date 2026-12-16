; Count initial characters not in the NUL-terminated rejection set.
; Scan each byte using native pointers, no pointer subtraction.
        .text
        .globl strcspn
strcspn:
        move 3,1
        setz 1,
strcspn_next:
        ldb 4,3
        jumpe 4,strcspn_done
        move 5,2
strcspn_set:
        ldb 6,5
        jumpe 6,strcspn_accept
        camn 6,4
         popj 17,
        ibp 5
        jrst strcspn_set
strcspn_accept:
        ibp 3
        aoja 1,strcspn_next
strcspn_done:
        popj 17,
