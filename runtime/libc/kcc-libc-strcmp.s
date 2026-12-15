	.text
	.globl	strcmp
; Compare unsigned 9-bit characters. Result in AC1, no stack use.
strcmp:
	move	3,1
	move	4,2
strcmp_loop:
	ldb	5,3
	ldb	6,4
	move	1,5
	sub	1,6
	jumpn	1,strcmp_done
	jumpe	5,strcmp_done
	ibp	3
	ibp	4
	jrst	strcmp_loop
strcmp_done:
	popj	17,
