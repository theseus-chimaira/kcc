	.text
	.globl	memmove
; Ordinary local C byte pointers (9-bit, no I/X, nonwrapping range).
; The return pointer remains in AC1; only call-clobbered ACs are used.
memmove:
	camn 1,2
	popj 17,
	jumpe 3,memmove_done

	move 4,1
	tlc 4,0770000
	move 5,2
	tlc 5,0770000
	rot 4,6
	rot 5,6
	caml 4,5
	jrst memmove_backward
	jrst memcpy

memmove_backward:
	move 7,1
	move 6,2
	move 5,3
	andi 5,3
	move 4,3
	ash 4,-2
	add 7,4
	add 6,4
	jumpe 5,memmove_end_ready
memmove_advance_end:
	ibp 7
	ibp 6
	sojn 5,memmove_advance_end

memmove_end_ready:
	move 4,7
	xor 4,6
	tlne 4,0777700
	jrst memmove_reverse_bytes

memmove_reverse_peel:
	caige 3,4
	jrst memmove_reverse_bytes
	hlrz 4,7
	cain 4,0331100
	jrst memmove_reverse_words
	; Reverse a canonical local 9-bit pointer: increase P by 9.
	; P=36 wraps to P=0 in the preceding word. No carry into S.
	add 7,[0110000,,0]
	tlne 7,0400000
	sub 7,[0440000,,1]
	add 6,[0110000,,0]
	tlne 6,0400000
	sub 6,[0440000,,1]
	ldb 4,6
	dpb 4,7
	soja 3,memmove_reverse_peel

memmove_reverse_words:
	move 5,3
	ash 5,-2
	andi 3,3
	hrrz 7,7
	hrrz 6,6
memmove_reverse_word_loop:
	subi 6,1
	move 4,(6)
	subi 7,1
	movem 4,(7)
	sojn 5,memmove_reverse_word_loop
	jumpe 3,memmove_done
	hrli 7,0331100
	hrli 6,0331100

memmove_reverse_bytes:
	; Reverse a canonical local 9-bit pointer: increase P by 9.
	; P=36 wraps to P=0 in the preceding word. No carry into S.
	add 7,[0110000,,0]
	tlne 7,0400000
	sub 7,[0440000,,1]
	add 6,[0110000,,0]
	tlne 6,0400000
	sub 6,[0440000,,1]
	ldb 4,6
	dpb 4,7
	sojn 3,memmove_reverse_bytes

memmove_done:
	popj 17,
