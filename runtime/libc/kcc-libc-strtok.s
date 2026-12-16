; Stateful C tokenizer, one native word of private state.
; Skip delimiter runs until the first token byte; the same set
; scan then detects the token end. Delimiters may change per call.
        .bss
strtok_next:
        .blkw 1
        .text
        .globl strtok
strtok:
        move 3,1
        jumpn 3,strtok_start
        move 3,strtok_next
        jumpe 3,strtok_done
strtok_start:
        setz 1,
strtok_scan:
        ldb 5,3
        jumpe 5,strtok_eof
        move 4,2
strtok_set:
        ldb 6,4
        jumpe 6,strtok_accept
        came 5,6
         jrst strtok_set_next
        jumpe 1,strtok_advance
        setz 0,
        dpb 0,3
        ibp 3
        movem 3,strtok_next
        popj 17,
strtok_set_next:
        ibp 4
        jrst strtok_set
strtok_accept:
        jumpe 1,strtok_mark
        jrst strtok_advance
strtok_mark:
        move 1,3
strtok_advance:
        ibp 3
        jrst strtok_scan
strtok_eof:
        setzm strtok_next
strtok_done:
        popj 17,
