	.text
	.globl	memcpy
memcpy:
	jumpe 3,memcpy_done
	move 6,1

	move 4,6
	xor 4,2
	tlne 4,0777700
	jrst memcpy_byte_loop

memcpy_peel:
	caige 3,4
	jrst memcpy_byte_loop
	hlrz 4,6
	cain 4,0331100
	jrst memcpy_words
	ldb 4,2
	dpb 4,6
	ibp 2
	ibp 6
	soja 3,memcpy_peel

memcpy_words:
	move 5,3
	ash 5,-2
	andi 3,3
	hrrz 6,6
	hrrz 2,2
	; Copy complete words with BLT, including the single-word case.
	; Keep both next-word addresses independently of BLT's final AC.
	move 4,6
	hrl 4,2
	add 6,5
	blt 4,-1(6)
	add 2,5
memcpy_tail:
	jumpe 3,memcpy_done
	hrli 6,0331100
	hrli 2,0331100

memcpy_byte_loop:
	ldb 4,2
	dpb 4,6
	ibp 2
	ibp 6
	sojn 3,memcpy_byte_loop

memcpy_done:
	popj 17,
